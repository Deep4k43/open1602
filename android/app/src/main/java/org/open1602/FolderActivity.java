// SPDX-License-Identifier: GPL-3.0-or-later
package org.open1602;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.view.View;
import android.widget.Button;
import android.widget.TextView;

import java.io.File;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;

public class FolderActivity extends Activity {
    private static final int PICK_GAME = 1;
    // Serialize imports even if Android recreates this activity during a copy.
    private static final ExecutorService worker = Executors.newSingleThreadExecutor();
    private Future<?> task;
    private TextView status;
    private Button play, choose;
    private File game;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        setContentView(R.layout.folder);
        status = findViewById(R.id.status);
        play = findViewById(R.id.play);
        choose = findViewById(R.id.choose);
        play.setOnClickListener(v -> {
            startActivity(new Intent(this, MainActivity.class)
                    .putExtra("gameDir", game.getAbsolutePath()));
            finish();
        });
        choose.setOnClickListener(v -> {
            if (task != null) {
                task.cancel(true);
                ready("Import cancelled.");
                return;
            }
            try {
                startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
                        .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION), PICK_GAME);
            } catch (ActivityNotFoundException e) {
                status.setText("Enable Android’s Files app to choose a folder.");
            }
        });
        ready(null);
    }

    private void ready(String message) {
        task = null;
        game = new File(getNoBackupFilesDir(), getPreferences(0).getString("slot", "game-a"));
        if (!game.isDirectory()) game = getExternalFilesDir(null);
        boolean valid = game != null && GameImport.valid(game);
        play.setVisibility(valid ? View.VISIBLE : View.GONE);
        TextView hint = findViewById(R.id.hint);
        if (valid) {
            hint.setText("Tap to select • Swipe to pan or scroll • Pinch to zoom\n"
                    + "Hold and release for right-click • Hold and drag to select an area");
        }
        choose.setText(valid ? "Change folder" : "Choose folder");
        status.setText(message != null ? message : valid ? "Game files ready." :
                "Select the Anno 1602 folder containing haeuser.cod and gfx, then tap “Use this folder”.");
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != PICK_GAME || result != RESULT_OK || data == null || data.getData() == null) return;
        Uri tree = data.getData();
        play.setVisibility(View.GONE);
        choose.setText("Cancel import");
        status.setText("Checking game files…");
        String old = getPreferences(0).getString("slot", "game-a");
        String next = old.equals("game-a") ? "game-b" : "game-a";
        File dest = new File(getNoBackupFilesDir(), next);
        int current = ++generation;
        task = worker.submit(() -> {
            try {
                GameImport.copy(getContentResolver(), tree, dest, count ->
                        update(current, () -> status.setText("Importing game files… " + count + " copied")));
                update(current, () -> {
                    getPreferences(0).edit().putString("slot", next).apply();
                    File previous = new File(getNoBackupFilesDir(), old);
                    worker.execute(() -> GameImport.clear(previous));
                    ready("Import complete. Your original folder is unchanged.");
                });
            } catch (Exception e) {
                GameImport.clear(dest);
                update(current, () -> ready("Import failed. " + e.getMessage()));
            }
        });
    }

    private int generation;

    private void update(int current, Runnable action) {
        runOnUiThread(() -> {
            if (current == generation && task != null && !isDestroyed() && !isFinishing()) action.run();
        });
    }

    @Override
    protected void onDestroy() {
        if (task != null) task.cancel(true);
        super.onDestroy();
    }
}
