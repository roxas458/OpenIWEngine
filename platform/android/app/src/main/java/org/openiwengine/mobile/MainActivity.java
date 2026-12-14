// SPDX-License-Identifier: GPL-3.0-only
package org.openiwengine.mobile;

import org.libsdl.app.SDLActivity;

public final class MainActivity extends SDLActivity {
    @Override protected String[] getLibraries() {
        return new String[] { "SDL3", "main" };
    }
}
