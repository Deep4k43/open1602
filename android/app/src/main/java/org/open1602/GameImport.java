// SPDX-License-Identifier: GPL-3.0-or-later
package org.open1602;

import android.content.ContentResolver;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.function.IntConsumer;

final class GameImport {
    // Keep in sync with GameDirectory::missing_file in engine/assets/src/game_directory.cpp.
    private static final String[] REQUIRED = {
        "haeuser.cod", "figuren.cod", "toolgfx/stadtfld.col", "gfx/stadtfld.bsh"
    };

    static boolean valid(File root) {
        for (String path : REQUIRED) {
            File file = root;
            for (String part : path.split("/")) {
                File[] matches = file.listFiles((dir, name) -> part.equalsIgnoreCase(name));
                if (matches == null || matches.length == 0) return false;
                file = matches[0];
            }
            if (!file.isFile()) return false;
        }
        return true;
    }

    private static final class Entry {
        final String id, name;
        final boolean directory;

        Entry(Cursor cursor) throws IOException {
            id = cursor.getString(0);
            name = cursor.getString(1);
            directory = Document.MIME_TYPE_DIR.equals(cursor.getString(2));
            if (id == null || name == null || name.isEmpty() || name.equals(".") || name.equals("..")
                    || name.contains("/") || name.indexOf(0) >= 0) {
                throw new IOException("Invalid file name from storage provider.");
            }
        }
    }

    private final ContentResolver resolver;
    private final Uri tree;
    private final IntConsumer progress;
    private final byte[] buffer = new byte[65536];
    private int count;

    private GameImport(ContentResolver resolver, Uri tree, IntConsumer progress) {
        this.resolver = resolver;
        this.tree = tree;
        this.progress = progress;
    }

    private List<Entry> children(String id) throws IOException {
        Uri uri = DocumentsContract.buildChildDocumentsUriUsingTree(tree, id);
        String[] fields = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE};
        List<Entry> items = new ArrayList<>();
        try (Cursor cursor = resolver.query(uri, fields, null, null, null)) {
            if (cursor == null || cursor.getExtras().getBoolean(DocumentsContract.EXTRA_LOADING))
                throw new IOException("Folder unavailable. Check the SD card and try again.");
            while (cursor.moveToNext()) items.add(new Entry(cursor));
        }
        return items;
    }

    static void copy(ContentResolver resolver, Uri tree, File dest, IntConsumer progress) throws IOException {
        GameImport importer = new GameImport(resolver, tree, progress);
        clear(dest);
        List<Entry> root = importer.children(DocumentsContract.getTreeDocumentId(tree));
        for (String path : REQUIRED) {
            List<Entry> entries = root;
            for (String part : path.split("/")) {
                Entry found = null;
                for (Entry e : entries) {
                    if (part.equalsIgnoreCase(e.name)) {
                        found = e;
                        break;
                    }
                }
                if (found == null || found.directory != path.startsWith(part + "/"))
                    throw new IOException("Missing " + path + ". Select the installed Anno 1602 folder.");
                if (found.directory) entries = importer.children(found.id);
            }
        }
        importer.copyDirectory(root, dest, 0);
        if (!valid(dest)) throw new IOException("Game files incomplete. Try again.");
    }

    private void copyDirectory(List<Entry> entries, File dest, int depth) throws IOException {
        if (depth > 64 || !dest.mkdir()) throw new IOException("Cannot create folder. Check free space.");
        for (Entry e : entries) {
            if (Thread.currentThread().isInterrupted()) throw new IOException("Cancelled.");
            File file = new File(dest, e.name);
            if (e.directory) {
                copyDirectory(children(e.id), file, depth + 1);
                continue;
            }
            Uri uri = DocumentsContract.buildDocumentUriUsingTree(tree, e.id);
            if (!file.createNewFile()) throw new IOException("Duplicate file " + e.name);
            try (InputStream in = resolver.openInputStream(uri);
                 FileOutputStream out = new FileOutputStream(file)) {
                if (in == null) throw new IOException("Cannot read " + e.name);
                int n;
                while ((n = in.read(buffer)) != -1) {
                    if (Thread.currentThread().isInterrupted()) throw new IOException("Cancelled.");
                    out.write(buffer, 0, n);
                }
            }
            if (++count % 20 == 0) progress.accept(count);
        }
    }

    // Called only for app-private import slots, never for the selected tree.
    static void clear(File file) {
        File[] children = file.listFiles();
        if (children != null) for (File child : children) clear(child);
        file.delete();
    }
}
