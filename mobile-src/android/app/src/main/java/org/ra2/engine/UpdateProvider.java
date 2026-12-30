package org.ra2.engine;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import java.io.File;
import java.io.FileNotFoundException;

/* JADX INFO: loaded from: classes2.dex */
public final class UpdateProvider extends ContentProvider {
    static final String MIME = "application/vnd.android.package-archive";
    static final Uri URI = Uri.parse("content://org.ra2.engine.updates/latest.apk");

    static File file(Context c) {
        return new File(c.getCacheDir(), "verified-update.apk");
    }

    @Override // android.content.ContentProvider
    public boolean onCreate() {
        return true;
    }

    @Override // android.content.ContentProvider
    public String getType(Uri u) {
        if (URI.equals(u)) {
            return MIME;
        }
        return null;
    }

    @Override // android.content.ContentProvider
    public ParcelFileDescriptor openFile(Uri u, String mode) throws FileNotFoundException {
        if (!URI.equals(u) || !"r".equals(mode)) {
            throw new FileNotFoundException();
        }
        return ParcelFileDescriptor.open(file(getContext()), 268435456);
    }

    @Override // android.content.ContentProvider
    public Cursor query(Uri u, String[] cols, String selection, String[] args, String sort) {
        if (!URI.equals(u)) {
            return null;
        }
        if (cols == null) {
            cols = new String[]{"_display_name", "_size"};
        }
        MatrixCursor cursor = new MatrixCursor(cols);
        MatrixCursor.RowBuilder row = cursor.newRow();
        for (String key : cols) {
            if ("_display_name".equals(key)) {
                row.add("VERA20K.apk");
            } else if ("_size".equals(key)) {
                row.add(Long.valueOf(file(getContext()).length()));
            } else {
                row.add(null);
            }
        }
        return cursor;
    }

    @Override // android.content.ContentProvider
    public Uri insert(Uri u, ContentValues v) {
        throw new UnsupportedOperationException();
    }

    @Override // android.content.ContentProvider
    public int update(Uri u, ContentValues v, String s, String[] a) {
        throw new UnsupportedOperationException();
    }

    @Override // android.content.ContentProvider
    public int delete(Uri u, String s, String[] a) {
        throw new UnsupportedOperationException();
    }
}
