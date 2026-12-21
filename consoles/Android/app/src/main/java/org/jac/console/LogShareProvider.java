/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-18 */
package org.jac.console;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import org.jac.console.session.DiagnosticLog;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.OutputStreamWriter;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.Arrays;
import java.util.Comparator;
import java.util.UUID;

/** Narrow read-only provider for explicitly shared text files in private cache. */
public final class LogShareProvider extends ContentProvider {
    public static final String AUTHORITY = "org.jac.console.logshare";
    private static final String DIRECTORY = "jac-log-shares";
    private static final String NAME_PATTERN = "jac-(?:application-)?log-[0-9]{8}-[0-9]{6}(?:-[a-f0-9]{8})?\\.txt";
    private static final int KEEP = 5;

    public static String suggestedName() {
        return suggestedName(false);
    }
    static String suggestedName(boolean application) {
        return (application?"jac-application-log-":"jac-log-") + LocalDateTime.now().format(DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss")) + ".txt";
    }

    static synchronized Uri create(Context context, DiagnosticLog.Snapshot snapshot) throws IOException {
        return createText(context,snapshot.text(),false);
    }

    static synchronized Uri createText(Context context,String text,boolean application) throws IOException {
        File dir = new File(context.getCacheDir(), DIRECTORY);
        if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("Cannot create log cache");
        File[] previous = dir.listFiles(f -> f.isFile() && f.getName().matches(NAME_PATTERN));
        if (previous != null) {
            Arrays.sort(previous, Comparator.comparingLong(File::lastModified).reversed());
            for (int i = 0; i < previous.length; ++i) {
                // Bound exports and discard old files when the operator next shares.
                if (i >= KEEP-1 || System.currentTimeMillis()-previous[i].lastModified() > 86_400_000L)
                    if (!previous[i].delete()) throw new IOException("Cannot clear old log export");
            }
        }
        String name = suggestedName(application).replace(".txt", "-" + UUID.randomUUID().toString().substring(0,8) + ".txt");
        File file = new File(dir, name);
        try (OutputStreamWriter out = new OutputStreamWriter(new FileOutputStream(file), StandardCharsets.UTF_8)) {
            out.write(text);
        } catch (IOException e) {
            file.delete();
            throw e;
        }
        return new Uri.Builder().scheme("content").authority(AUTHORITY).appendPath(name).build();
    }

    static void write(java.io.Writer out, DiagnosticLog.Snapshot snapshot) throws IOException {
        boolean first = true;
        for (DiagnosticLog.Entry entry : snapshot.entries) {
            if (!first) out.write('\n');
            out.write(entry.text); first = false;
        }
    }

    @Override public boolean onCreate() { return true; }

    private File resolve(Uri uri) throws FileNotFoundException {
        Context context = getContext();
        if (context == null || !"content".equals(uri.getScheme()) || !AUTHORITY.equals(uri.getAuthority()) ||
                uri.getPathSegments().size() != 1) throw new FileNotFoundException("Invalid log URI");
        String name = uri.getLastPathSegment();
        if (name == null || !name.matches(NAME_PATTERN)) throw new FileNotFoundException("Invalid log name");
        File file = new File(new File(context.getCacheDir(), DIRECTORY), name);
        if (!file.isFile()) throw new FileNotFoundException("Log export not available");
        return file;
    }

    @Override public String getType(Uri uri) {
        return "text/plain";
    }

    @Override public Cursor query(Uri uri, String[] projection, String selection,
                                  String[] selectionArgs, String sortOrder) {
        File file;
        try { file = resolve(uri); }
        catch (FileNotFoundException e) { return null; }
        String[] columns = projection == null ? new String[]{OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE} : projection;
        MatrixCursor cursor = new MatrixCursor(columns, 1);
        Object[] values = new Object[columns.length];
        for (int i = 0; i < columns.length; i++) {
            if (OpenableColumns.DISPLAY_NAME.equals(columns[i])) values[i] = file.getName();
            else if (OpenableColumns.SIZE.equals(columns[i])) values[i] = file.length();
        }
        cursor.addRow(values);
        return cursor;
    }

    @Override public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        if (!"r".equals(mode)) throw new FileNotFoundException("Read-only log export");
        return ParcelFileDescriptor.open(resolve(uri), ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override public Uri insert(Uri uri, ContentValues values) { throw new UnsupportedOperationException(); }
    @Override public int delete(Uri uri, String selection, String[] args) { throw new UnsupportedOperationException(); }
    @Override public int update(Uri uri, ContentValues values, String selection, String[] args) {
        throw new UnsupportedOperationException();
    }
}
