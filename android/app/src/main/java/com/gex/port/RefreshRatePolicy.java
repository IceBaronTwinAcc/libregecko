package com.gex.port;

final class RefreshRatePolicy {
    private RefreshRatePolicy() {}

    static float select(float[] rates, int target) {
        if (target <= 0) return 0;
        float best = 0;
        for (float rate : rates) {
            float multiple = rate / target;
            if (!Float.isFinite(rate) || multiple < 0.98f
                || Math.abs(multiple - Math.round(multiple)) > 0.02f) {
                continue;
            }
            if (best == 0 || rate < best) {
                best = rate;
            }
        }
        return best;
    }
}
