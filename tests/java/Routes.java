import java.util.Random;
import mcjty.lostcities.worldgen.highway.*;
import mcjty.lostcities.worldgen.lost.*;
public class Routes {
    static float potential(int x, int z) {
        float v = 0;
        for (int u = x - 8; u <= x + 8; u++)
            for (int w = z - 8; w <= z + 8; w++) {
                if (new Random(w * 797003437L + u * 295075153L).nextDouble() >= .01)
                    continue;
                int r = 50 + new Random(w * 100001653L + u * 295075153L).nextInt(78);
                double d = Math.sqrt((u - x) * (u - x) + (z - w) * (z - w)) * 16;
                if (d < r)
                    v += (float) ((r - d) / r);
            }
        return Math.min(1, v);
    }
    public static void main(String[] args) {
        for (long seed : new long[] {276, -79, 1234567890}) {
            var settings = new HighwayPlannerSettings(128, 16, .2f, 2, 64, 320, 2, 40, 1f, 3, 0, 10, 10);
            var planner =
                new IntercityHighwayPlanner(seed, "minecraft:overworld", settings, Routes::potential);
            long hash = 1;
            int count = 0;
            for (int x = -96; x <= 96; x++)
                for (int z = -96; z <= 96; z++) {
                    var h = planner.getHighwayInfo(x, z);
                    int mask = (h.xLevel() >= 0 ? 1 : 0) + (h.zLevel() >= 0 ? 2 : 0);
                    hash = hash * 31 + mask;
                    if (mask > 0)
                        count++;
                }
            System.out.printf("%d %016x %d%n", seed, hash, count);
        }
    }
}