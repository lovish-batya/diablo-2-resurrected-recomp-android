package com.lovish.d2rmobile;

import android.content.ContentResolver;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Locale;

/** Finding and describing the game packages inside a folder the player picked with the system document picker. */
final class SafPackages {
    static final class Doc {
        final Uri uri;
        final String name;
        final long size;
        Doc(Uri uri, String name, long size) { this.uri = uri; this.name = name; this.size = size; }

        /** Part of the Diablo II: Resurrected title ids (base, update, add-ons); used only to preselect. */
        boolean looksLikeTheGame() { return name.contains("010072601435"); }
    }

    private static final int MAX_DEPTH = 3;
    private static final int MAX_FILES = 500;

    private SafPackages() { }

    static boolean isPackage(String name) {
        String lower = name.toLowerCase(Locale.ROOT);
        return lower.endsWith(".nsp") || lower.endsWith(".xci");
    }

    /** All .nsp/.xci files under the picked tree (to a small depth), sorted by name. */
    static List<Doc> find(ContentResolver resolver, Uri tree) throws IOException {
        List<Doc> found = new ArrayList<>();
        String root = DocumentsContract.getTreeDocumentId(tree);
        walk(resolver, tree, root, 0, found);
        Collections.sort(found, (a, b) -> a.name.compareToIgnoreCase(b.name));
        return found;
    }

    private static void walk(ContentResolver resolver, Uri tree, String parent, int depth, List<Doc> out) throws IOException {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, parent);
        String[] columns = {DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_SIZE, DocumentsContract.Document.COLUMN_MIME_TYPE};
        try (Cursor cursor = resolver.query(children, columns, null, null, null)) {
            if (cursor == null) throw new IOException("the folder cannot be listed");
            while (cursor.moveToNext() && out.size() < MAX_FILES) {
                String id = cursor.getString(0), name = cursor.getString(1);
                if (name == null) continue;
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(cursor.getString(3))) {
                    if (depth < MAX_DEPTH) walk(resolver, tree, id, depth + 1, out);
                } else if (isPackage(name)) {
                    out.add(new Doc(DocumentsContract.buildDocumentUriUsingTree(tree, id), name,
                            cursor.isNull(2) ? -1 : cursor.getLong(2)));
                }
            }
        }
    }

    static Doc describe(ContentResolver resolver, Uri uri) throws IOException {
        if ("file".equals(uri.getScheme())) {   // debug builds hand the service plain files
            java.io.File file = new java.io.File(uri.getPath());
            if (!file.isFile()) throw new IOException("the selected file cannot be read");
            return new Doc(uri, file.getName(), file.length());
        }
        try (Cursor cursor = resolver.query(uri, new String[] {OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE}, null, null, null)) {
            if (cursor == null || !cursor.moveToFirst()) throw new IOException("the selected file cannot be read");
            String name = cursor.getString(0);
            return new Doc(uri, name == null ? "package.nsp" : name, cursor.isNull(1) ? -1 : cursor.getLong(1));
        }
    }
}
