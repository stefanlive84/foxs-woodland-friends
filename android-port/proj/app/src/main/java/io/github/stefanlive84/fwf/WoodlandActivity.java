package io.github.stefanlive84.fwf;

import org.libsdl.app.SDLActivity;

/* Fox's Woodland Friends: the SDL activity; the game itself is native (libmain.so). */
public class WoodlandActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }
}
