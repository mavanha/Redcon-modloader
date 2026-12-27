package com.bytes14.redconpvp.patcher;

import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.util.AtomicFile;
import java.io.*;
import org.json.*;
import redcon.shared.FortStore;

public final class FortProvider extends ContentProvider {
    public boolean onCreate() { return true; }

    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        if (!FortStore.URI.equals(uri) || !"r".equals(mode)) throw new FileNotFoundException();
        try { return ModLibrary.snapshot(getContext()); }
        catch(Exception e){ throw new FileNotFoundException(e.toString()); }
    }

    public String getType(Uri uri) { return FortStore.URI.equals(uri) ? "application/json" : null; }
    public Cursor query(Uri u,String[] p,String s,String[] a,String o) { throw new UnsupportedOperationException(); }
    private static AtomicFile templates(Context c) {
        return new AtomicFile(new File(c.getFilesDir(),"vanilla-v1.json"));
    }

    static synchronized String scenes(Context c) throws IOException {
        AtomicFile file = templates(c);
        if (!file.getBaseFile().exists()) return "{}";
        try (FileInputStream in=file.openRead()) { return FortStore.read(in); }
    }

    public Uri insert(Uri uri, ContentValues values) {
        if (!FortStore.TEMPLATES.equals(uri)) throw new UnsupportedOperationException();
        if (!"net.hexage.redmod".equals(getCallingPackage()))
            throw new SecurityException("Only REDMOD may export templates");
        byte[] packed = values.getAsByteArray("scenes");
        if (packed==null || packed.length>400*1024) throw new IllegalArgumentException("Invalid snapshot");
        synchronized (FortProvider.class) {
            try (InputStream in=new java.util.zip.GZIPInputStream(new ByteArrayInputStream(packed))) {
                String text=FortStore.read(in);
                JSONObject scenes=new JSONObject(text);
                if (scenes.length()==0) throw new JSONException("No templates");
                for (java.util.Iterator<String> it=scenes.keys();it.hasNext();)
                    scenes.getJSONObject(it.next()).getJSONArray("grid");
                AtomicFile file=templates(getContext());
                FileOutputStream out=file.startWrite();
                try {
                    out.write(text.getBytes("UTF-8"));
                    file.finishWrite(out);
                } catch(IOException e) {
                    file.failWrite(out);
                    throw e;
                }
                return uri;
            } catch(Exception e) { throw new IllegalArgumentException("Invalid templates",e); }
        }
    }
    public int update(Uri u,ContentValues v,String s,String[] a) { throw new UnsupportedOperationException(); }
    public int delete(Uri u,String s,String[] a) { throw new UnsupportedOperationException(); }
}
