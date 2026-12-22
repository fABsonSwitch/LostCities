import mcjty.lostcities.varia.NoiseGeneratorPerlin;
import net.minecraft.world.level.levelgen.LegacyRandomSource;

public class Ruins {
    public static void main(String[] args) {
        for (long seed : new long[]{276, -79, 1234567890}) {
            var source = new LegacyRandomSource(seed);
            new NoiseGeneratorPerlin(source, 4); // rubble
            var leaves = new NoiseGeneratorPerlin(source, 4);
            var ruin = new NoiseGeneratorPerlin(source, 4);
            long heights = 1, growth = 1;
            for (int x = -8; x <= 8; x++) {
                for (int z = -8; z <= 8; z++) {
                    for (double v : ruin.getRegion(null, x*16, z*16, 16, 16, .0625, .0625, 1))
                        heights = heights * 31 + (int)v;
                    for (double v : leaves.getRegion(null, x*64, z*64, 16, 16, .015625, .015625, 4))
                        growth = growth * 31 + (int)(v / 2.);
                }
            }
            System.out.printf("Ruin height and leaves %x %x%n", heights, growth);
        }
    }
}
