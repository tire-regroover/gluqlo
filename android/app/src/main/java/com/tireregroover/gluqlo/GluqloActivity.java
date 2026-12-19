package com.tireregroover.gluqlo;

import org.libsdl.app.SDLActivity;

/**
 * The gluqlo activity. SDL3 and SDL3_ttf are linked statically into libmain.so, so the
 * default SDLActivity list of libraries to load ("SDL3", "main") would fail on the
 * missing libSDL3.so. Only libmain.so needs loading here.
 */
public class GluqloActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    /**
     * gluqlo takes screensaver-style flags. The Android build forces fullscreen in
     * gluqlo.c, so the only argument worth passing is the 12-hour clock, which mirrors
     * the desktop preview captures. Add flags here to try others.
     */
    @Override
    protected String[] getArguments() {
        return new String[] { "-ampm" };
    }
}
