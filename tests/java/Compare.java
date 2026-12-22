import java.util.Random;
import mcjty.lostcities.varia.QualityRandom;
import mcjty.lostcities.worldgen.lost.*;
import mcjty.lostcities.worldgen.street.*;
class Compare {
    public static void main(String[] args) {
        for (long seed : new long[] {276, -79, 1234567890}) {
            var st = new HierarchicalStreetPlanner(seed, "minecraft:overworld",
                new StreetPlannerSettings(8, 8, .45f, 4, 0, 2, 0, 2, 4, 3, .4f, 2, 5));
            var map = new CityRarityMap(seed, 7, .2, .1);
            long hash = 1, noise = 1, rng = 1, blasts = 1;
            for (int x = -96; x <= 96; x++)
                for (int z = -96; z <= 96; z++) {
                    hash = hash * 31 + st.getRoadType(x, z).ordinal();
                    noise = noise * 31 + Float.floatToIntBits(map.getCityFactor(x, z));
                    rng = rng * 31
                        + new QualityRandom(seed + z * 341873128712L + x * 132897987541L).nextInt(100000);
                    for (int kind = 0; kind < 2; kind++) {
                        boolean big = kind == 1;
                        Random rand = new Random(seed + z * (big ? 295075153L : 1400305337L)
                            + x * (big ? 797003437L : 573259391L));
                        if (rand.nextFloat() < (big ? .002f : .03f)) {
                            blasts = blasts * 31 + (big ? 15 : 5) + rand.nextInt(big ? 20 : 7);
                            blasts = blasts * 31 + x * 16 + rand.nextInt(16);
                            blasts = blasts * 31 + (big ? 75 : 60) + rand.nextInt(big ? 15 : 40);
                            blasts = blasts * 31 + z * 16 + rand.nextInt(16);
                        }
                    }
                }
            System.out.printf("%d %016x %016x %016x %016x%n", seed, hash, noise, rng, blasts);
        }
    }
}