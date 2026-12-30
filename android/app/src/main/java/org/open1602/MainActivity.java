// SPDX-License-Identifier: GPL-3.0-or-later
package org.open1602;

import java.io.File;
import org.libsdl.app.SDLActivity;

public class MainActivity extends SDLActivity {
    @Override
    protected String[] getArguments() {
        // Expect haeuser.cod and gfx/ directly inside the app's external files directory.
        File data = getExternalFilesDir(null);
        if (data == null) {
            data = getFilesDir();
        }
        return new String[] {"--game-dir", data.getAbsolutePath()};
    }
}
