package com.gex.port;

public final class RefreshRatePolicyTest {
    public static void main(String[] args) {
        check(new float[] {120, 90, 60}, 60, 60);
        check(new float[] {120, 90, 60, 30}, 30, 30);
        check(new float[] {120, 90, 60}, 30, 60);
        check(new float[] {90, 120}, 60, 120);
        check(new float[] {59.94f, 120}, 60, 59.94f);
        check(new float[] {90}, 60, 0);
        check(new float[] {Float.NaN, Float.POSITIVE_INFINITY, 0}, 60, 0);
        check(new float[] {}, 30, 0);
    }

    private static void check(float[] rates, int target, float expected) {
        float selected = RefreshRatePolicy.select(rates, target);
        if (selected != expected) {
            throw new AssertionError("Refresh rate " + selected + " != " + expected);
        }
    }
}
