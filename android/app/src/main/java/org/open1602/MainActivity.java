// SPDX-License-Identifier: GPL-3.0-or-later
package org.open1602;

import org.libsdl.app.SDLActivity;

public class MainActivity extends SDLActivity {
    @Override
    protected String[] getArguments() {
        return new String[] {"--no-intro", "--game-dir", getIntent().getStringExtra("gameDir")};
    }
}
