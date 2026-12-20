# gluqlo build facts (master codespace)
- No system SDL3 dev package here, but prebuilt desktop libs exist:
  `~/.copilot/session-state/8394c092-*/gluqlo-linux-x86_64/lib` (SDL3 3.4.22 + ttf 0.2.2).
  Compile with headers from `android/app/jni/SDL/include` + `SDL_ttf/include` (same 3.4.22),
  link `-L$SDLIB -Wl,-rpath,$SDLIB -lSDL3 -lSDL3_ttf`. Full desktop binary builds this way.
- Sources compile as C++ (`g++ -std=c++17`); FONT/DATE_FONT_* macros must be defined.
- Menu behavior test: `dev/tools/test_menu_fling.sh` (dummy video driver, exits non-zero on failure).
- Menu fling: velocity tracked in menu_handle_event from tfinger.timestamp; menu_tick() called
  from render_application_overlay(); main loop uses SDL_WaitEventTimeout(16) while animating.
- AC_BACK must be handled in menu_handle_event (returns MENU_ACTION_CLOSE); the app-level
  SDLK_AC_BACK case in gluqlo.c is only reached when the menu is closed.
