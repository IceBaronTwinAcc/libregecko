package com.gex.port;

public class BgfxSessionTestActivity extends GexActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "gex_bgfx_android_test" };
    }

    @Override
    protected String[] getArguments() {
        return new String[] { getIntent().getStringExtra("renderer-api"), "--android-session" };
    }
}
