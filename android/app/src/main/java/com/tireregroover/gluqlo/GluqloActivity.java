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
     * gluqlo.c and the 12-hour AM/PM clock is the default, so no arguments are needed.
     * Add flags here to try others (e.g. "-24h" for the 24-hour clock).
     */
    @Override
    protected String[] getArguments() {
        return new String[] {};
    }
}
