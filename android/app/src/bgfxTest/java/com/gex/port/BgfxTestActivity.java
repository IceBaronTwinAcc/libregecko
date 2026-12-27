package com.gex.port;

import org.libsdl.app.SDLActivity;

public class BgfxTestActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "gex_bgfx_android_test" };
    }

    @Override
    protected String[] getArguments() {
        String api = getIntent().getStringExtra("renderer-api");
        return api == null ? new String[0] : new String[] { api };
    }
}
