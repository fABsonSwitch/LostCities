import mcjty.lostcities.config.LostCityProfile;
import mcjty.lostcities.varia.ChunkCoord;
import mcjty.lostcities.worldgen.IDimensionInfo;
import mcjty.lostcities.worldgen.lost.Railway;

public class RailProbe implements IDimensionInfo {
    final LostCityProfile profile = new LostCityProfile();
    public LostCityProfile getProfile() {return profile;}
    public long getSeed() {return 276;}

    public static void main(String[] args) {
        RailProbe world = new RailProbe();
        for (boolean sparse : new boolean[]{false, true}) {
            Railway.cleanCache();
            world.profile.RAILWAYS_CAN_END = sparse;
            long signature = 1;
            for (int x = -96; x <= 96; x++)
                for (int z = -96; z <= 96; z++) {
                    var rail = Railway.getRailChunkType(new ChunkCoord(x,z), world, world.profile);
                    signature = signature * 31 + rail.getType().ordinal();
                    signature = signature * 31 + rail.getRails();
                    signature = signature * 31 + rail.getLevel();
                }
            System.out.printf("Rail sparse=%b %x%n", sparse, signature);
        }
    }
}
