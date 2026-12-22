// Registered only on the authoritative host. Read-only inspection never requests new chunks.
struct TemplateArg {
    string part;
};
static bool validPart(string const &name) {
    return !name.empty() && name.size() <= 64 &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == string::npos;
}
static fs::path editorDirectory() {
    auto p = ll::mod::NativeMod::current()->getConfigDir() / "editor";
    fs::create_directories(p);
    return p;
}
static void exportVolume(BlockSource &region, BlockPos pos, int height, fs::path const &path) {
    if (pos.y < -64 || pos.y + height > 320)
        throw std::runtime_error("Selection outside the Overworld");
    Json layers = Json::array(), palette = Json::array();
    std::map<string, char> keys;
    for (int y = 0; y < height; y++) {
        Json layer = Json::array();
        for (int z = 0; z < 16; z++) {
            string row;
            for (int x = 0; x < 16; x++) {
                auto const &block = region.getBlock(BlockPos(pos.x + x, pos.y + y, pos.z + z));
                string id = block.getTypeName() + "@" + std::to_string(block.getData());
                auto [it, inserted] = keys.try_emplace(id, char(33 + keys.size()));
                if (keys.size() > 94)
                    throw std::runtime_error("This part exceeds 94 block states");
                if (inserted)
                    palette.push_back(Json{{"char", string(1, it->second)}, {"block", id}});
                row += it->second;
            }
            layer.push_back(row);
        }
        layers.push_back(layer);
    }
    Json result = {{"xsize", 16}, {"zsize", 16}, {"slices", layers}, {"palette", {{"palette", palette}}}};
    std::ofstream stream(path);
    stream.exceptions(std::ios::badbit | std::ios::failbit);
    stream << result.dump(2);
    stream.close();
}
static void commands() {
    auto &cmd = ll::command::CommandRegistrar::getServerInstance().getOrCreateCommand(
        "lostcities", "LostCities generation and editor", CommandPermissionLevel::GameDirectors);
    for (string op :
         {"stats", "audit", "map", "locate", "debug", "listparts", "palette", "saveprofile", "help"}) {
        cmd.overload().text(op).execute([op](CommandOrigin const &origin, CommandOutput &out) {
            auto r = live.load();
            if (!r)
                return out.error("LostCities is unavailable");
            try {
                if (op == "help")
                    return out.success(
                        "stats | audit | debug | locate | map | palette | listparts | saveprofile | "
                        "locatepart <part> | exportpart <part> | createpart <part> | "
                        "createbuilding <part> | editpart <part> | resumeedit | update");
                if (op == "audit") {
                    std::set<string> states = {"wooden_door@0", "wooden_door@1", "wooden_door@2",
                                               "wooden_door@3", "wooden_door@8", "wooden_door@9"};
                    auto visit = [&](auto &&self, Json const &obj) -> void {
                        if (obj.is_object() && obj.contains("block") && obj.at("block").is_string())
                            states.insert(obj.at("block").get<string>());
                        if (obj.is_structured())
                            for (auto const &child : obj)
                                self(self, child);
                    };
                    visit(visit, r->catalog.data);
                    size_t missing = 0;
                    for (auto const &id : states)
                        for (int turn = 0; turn < 4; turn++) {
                            if (!lookup(id, turn, true)) {
                                Host::get().log().warn("Unresolved block {} rotation {}", id, turn);
                                ++missing;
                            }
                        }
                    return out.success("Checked " + std::to_string(states.size()) +
                                       " catalog states in four rotations. Unresolved " +
                                       std::to_string(missing));
                }
                if (op == "stats")
                    return out.success(r->cfg.profile +
                                       (origin.getLevel() && expansionLevel.load() == origin.getLevel()
                                            ? " | existing world, new chunks only"
                                            : permitted(origin.getLevel()) ? " | city generation active"
                                                                     : " | protected, generation off") +
                                       " | dimension " + std::to_string(cityDimension.load()) + " | chunks " +
                                       std::to_string(generated.load()) + " | loot " +
                                       std::to_string(chests.load()) + " | spawners " +
                                       std::to_string(spawns.load()) + " | missing block actors " +
                                       std::to_string(missed.load()) + " | mobs " + r->pool.summary());
                if (op == "listparts" || op == "palette") {
                    string page;
                    for (auto const &[name, obj] :
                         r->catalog.data.at(op == "listparts" ? "parts" : "palettes").items()) {
                        if (page.size() > 340) {
                            out.success(page);
                            page.clear();
                        }
                        page += name + " ";
                    }
                    return out.success(page);
                }
                if (op == "saveprofile") {
                    auto dir = editorDirectory();
                    auto name = "profile-" +
                                std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) +
                                ".json";
                    fs::copy_file(dir.parent_path() / "config.json", dir / name);
                    return out.success("Saved config/editor/" + name);
                }
                if (!permitted(origin.getLevel()))
                    return out.success("Protected world. LostCities generation is off.");
                auto *level = origin.getLevel();
                auto dim = origin.getDimension();
                if (!level || !dim || !managed(int(dim->getDimensionId()), r->cfg))
                    return out.error("Run in a city-enabled dimension");
                if (!r->cfg.enabled)
                    return out.error("City generation is disabled");
                auto pos = origin.getBlockPosition();
                int x = divFloor(pos.x, 16), z = divFloor(pos.z, 16);
                auto seed = level->getSeed();
                auto settings = r->cfg;
                if (int(dim->getDimensionId()) == 1)
                    settings.dimensionKey = dimensionSalt("minecraft:the_nether");
                if (int(dim->getDimensionId()) > 2)
                    settings.dimensionKey = dimensionSalt("lostcities:lostcity");
                auto plan = [&](int dx, int dz) { return Plan(settings, seed, x + dx, z + dz); };
                if (op == "map") {
                    string map = "Planned terrain   # city  + street  = highway  @ here";
                    for (int v = -7; v <= 7; v++) {
                        map += '\n';
                        for (int u = -7; u <= 7; u++) {
                            auto p = plan(u, v);
                            map += !u && !v             ? '@'
                                   : p.highX || p.highZ ? '='
                                   : p.city             ? (p.streetX || p.streetZ ? '+' : '#')
                                                        : '.';
                        }
                    }
                    return out.success(map);
                }
                if (op == "locate") {
                    int best = 999999, bx = 0, bz = 0;
                    for (int u = -64; u <= 64; ++u)
                        for (int v = -64; v <= 64; ++v) {
                            int d = u * u + v * v;
                            if (d >= best || d > 4096)
                                continue;
                            if (r->cfg.spheres ? (mod(x + u - (r->cfg.origin ? 0 : 8), 16) ||
                                                  mod(z + v - (r->cfg.origin ? 0 : 8), 16) || !plan(u, v).hub)
                                : r->cfg.large ? largeFactor(seed, x + u, z + v) < .4f &&
                                                     !(r->cfg.origin && x + u == 0 && z + v == 0)
                                               : !isCenter(r->cfg, x + u, z + v))
                                continue;
                            if (!plan(u, v).city)
                                continue;
                            best = d;
                            bx = (x + u) * 16 + 8;
                            bz = (z + v) * 16 + 8;
                        }
                    if (best == 999999)
                        return out.error("No planned city centre within 64 chunks");
                    return out.success("Nearest planned city centre X " + std::to_string(bx) + " Z " +
                                       std::to_string(bz));
                }
                auto p = plan(0, 0);
                return out.success(r->cfg.profile + " | chunk " + std::to_string(x) + ", " +
                                   std::to_string(z) + (p.city ? " | city" : " | wilderness") +
                                   (p.streetX || p.streetZ ? " | street grid" : "") +
                                   (p.railX || p.railZ ? " | rail" : "") +
                                   (p.highX || p.highZ ? " | highway" : ""));
            } catch (std::exception const &e) {
                return out.error(e.what());
            }
        });
    }
    for (string op : {"exportpart", "createpart", "editpart", "locatepart", "createbuilding"}) {
        cmd.overload<TemplateArg>().text(op).required("part").execute(
            [op](CommandOrigin const &origin, CommandOutput &out, TemplateArg const &args) {
                auto r = live.load();
                if (!r)
                    return out.error("LostCities is unavailable");
                if (!origin.getLevel() || allowedLevel.load() != origin.getLevel())
                    return out.error("Protected world. LostCities placement is off.");
                if (!validPart(args.part))
                    return out.error("Use a lowercase part ID with underscores");
                auto *dim = origin.getDimension();
                if (!dim || int(dim->getDimensionId()) == 1 || !managed(int(dim->getDimensionId()), r->cfg) ||
                    !origin.getLevel())
                    return out.error("Run in a city-enabled dimension");
                auto pos = origin.getBlockPosition();
                int x = divFloor(pos.x, 16), z = divFloor(pos.z, 16);
                pos.x = x * 16;
                pos.z = z * 16;
                try {
                    auto &region = dim->getBlockSourceFromMainChunkSource();
                    if (!region.hasChunk(ChunkPos(x, z), true))
                        return out.error("Stand in a loaded chunk");
                    if (op == "exportpart") {
                        auto dest = editorDirectory() / ("part-" + args.part + ".json");
                        if (fs::exists(dest))
                            return out.error("Part export exists. Choose another name");
                        exportVolume(region, pos, 6, dest);
                        return out.success("Exported six layers from your feet into config/editor/" +
                                           dest.filename().string());
                    }
                    bool full = op == "createbuilding";
                    if (!r->catalog.data.at(full ? "buildings" : "parts").contains(args.part))
                        return out.error("Unknown template");
                    if (op == "locatepart") {
                        auto seed = origin.getLevel()->getSeed();
                        for (int distance = 0; distance <= 6; distance++)
                            for (int u = -distance; u <= distance; ++u)
                                for (int v = -distance; v <= distance; ++v) {
                                    if (std::max(abs(u), abs(v)) != distance)
                                        continue;
                                    auto cp = ChunkPos(x + u, z + v);
                                    if (!region.hasChunk(cp, true))
                                        continue;
                                    Plan p(r->cfg, seed, x + u, z + v);
                                    std::array<int, 256> heights;
                                    heights.fill(r->cfg.ground);
                                    Tile tile;
                                    tile.observe = &args.part;
                                    r->catalog.generate(tile, r->cfg, seed, x + u, z + v, heights, p);
                                    if (tile.match >= -64)
                                        return out.success("Predicted template X " + std::to_string(cp.x * 16) +
                                                           " Y " + std::to_string(tile.match) + " Z " +
                                                           std::to_string(cp.z * 16));
                                }
                        return out.error("No predicted match in the local six-chunk search");
                    }
                    Tile t;
                    if (pos.y < -64 || pos.y >= 320)
                        return out.error("Invalid height");
                    if (full) {
                        if (pos.y > 300 || pos.y < 0)
                            return out.error("Place a building between Y 0 and 300");
                        auto settings = r->cfg;
                        // Keep the full building below the height limit. A clipped
                        // preview cannot be safely round-tripped through the editor.
                        auto topLimit =
                            r->catalog.data.at("buildings").at(args.part).value("maxfloors", settings.high);
                        if (pos.y + 6 * (std::max(settings.high, topLimit) + 1) > 320)
                            return out.error("Insufficient height for this building");
                        settings.ground = pos.y;
                        settings.cellars = 0;
                        settings.ruins = 0;
                        r->catalog.building(t, settings, 42, x, z, 42, args.part);
                    } else {
                        if (pos.y + int(r->catalog.data.at("parts").at(args.part).at("slices").size()) > 320)
                            return out.error("Part exceeds build height");
                        r->catalog.stamp(t, r->catalog.base(42, false), args.part, pos.y, 42);
                    }
                    if (t.top < t.bottom)
                        return out.error("Empty template");
                    struct Edit {
                        BlockPos pos;
                        Block const *block;
                        char const *mob;
                    };
                    std::vector<Edit> edits;
                    for (int y = t.bottom; y <= t.top; ++y)
                        for (int v = 0; v < 16; ++v)
                            for (int u = 0; u < 16; ++u) {
                                auto state = t.at(u, y, v);
                                if (!state || *state == air || state->starts_with("minecraft:air@"))
                                    continue;
                                BlockPos target(pos.x + u, y, pos.z + v);
                                if (region.getBlock(target).getTypeName() != "minecraft:air")
                                    return out.error("Part needs an empty volume. Move above terrain");
                                auto block = lookup(*state, 0);
                                if (!block)
                                    return out.error("Unknown block");
                                char const *mob = nullptr;
                                if (block->getTypeName() == "minecraft:mob_spawner") {
                                    mob = r->pool.select(
                                        hash(origin.getLevel()->getSeed(), target.x, target.z, y + 64),
                                        state == &hardSpawner);
                                    if (!mob)
                                        continue;
                                }
                                edits.push_back({target, block, mob});
                            }
                    std::vector<BlockPos> panes;
                    for (auto const &[where, block, mob] : edits) {
                        if (!region.setBlock(where, *block, 3, nullptr, BlockChangeContext{}) &&
                            !(region.getBlock(where) == *block))
                            return out.error("Placement interrupted");
                        if (pane(block->getTypeName()))
                            panes.push_back(where);
                        if (block->getTypeName() == "minecraft:chest") {
                            auto seed = origin.getLevel()->getSeed();
                            if (!assignLoot(region, where, *r, seed, hash(seed, x, z, 1),
                                            divFloor(where.y - pos.y, 6), args.part.starts_with("rail_dungeon")))
                                return out.error("Chest could not be configured");
                        }
                        if (mob && !configureSpawner(region, where, mob)) {
                            if (auto empty = lookup(air, 0))
                                region.setBlock(where, *empty, 3, nullptr, BlockChangeContext{});
                            return out.error("Spawner could not be configured");
                        }
                    }
                    connectPanes(region, panes);
                    if (op == "editpart") {
                        std::ofstream f(editorDirectory() / "active.json");
                        f << Json{{"name", args.part}, {"x", pos.x}, {"y", pos.y}, {"z", pos.z}};
                    }
                    return out.success("Placed " + args.part + " at the northwest corner of the chunk");
                } catch (std::exception const &e) {
                    return out.error(e.what());
                }
        });
    }
    cmd.overload().text("resumeedit").execute([](CommandOrigin const &, CommandOutput &out) {
        try {
            auto j = Json::parse(std::ifstream(editorDirectory() / "active.json"));
            return out.success("Last edit " + j.dump());
        } catch (...) {
            return out.error("No saved edit location");
        }
    });
    cmd.overload().text("update").execute([](CommandOrigin const &, CommandOutput &out) {
        auto r = live.load();
        if (!r)
            return out.error("LostCities is unavailable");
        try {
            auto next = std::make_shared<Runtime>(*r);
            int count = 0;
            for (auto const &file : fs::directory_iterator(editorDirectory())) {
                auto name = file.path().stem().string();
                if (!name.starts_with("part-") || file.path().extension() != ".json" || file.is_symlink() ||
                    !file.is_regular_file())
                    continue;
                if (file.file_size() > 524288)
                    throw std::runtime_error("Part exceeds size limit");
                auto j = Json::parse(std::ifstream(file.path()));
                checkPart(j);
                next->catalog.data["parts"][name.substr(5)] = j;
                ++count;
            }
            if (!live.compare_exchange_strong(r, next))
                return out.error("World settings changed. Retry");
            return out.success("Loaded " + std::to_string(count) + " editor parts into memory");
        } catch (std::exception const &e) {
            return out.error(e.what());
        }
    });
}
