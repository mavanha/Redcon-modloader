package redcon.shared;

import android.content.Context;
import android.content.pm.ProviderInfo;
import android.net.Uri;
import java.io.*;
import org.json.*;

public final class FortStore {
    public static final String MANAGER = "com.redcon.modloader.patcher";
    public static final Uri URI = Uri.parse("content://" + MANAGER + ".forts/v1/snapshot");
    public static final int LIMIT = 4 * 1024 * 1024;

    public static String read(InputStream in) throws IOException {
        if (in == null) throw new IOException("No data returned");
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        for (int n; (n = in.read(buffer)) != -1;) {
            if (out.size() + n > LIMIT) throw new IOException("4 MiB limit exceeded");
            out.write(buffer, 0, n);
        }
        return out.toString("UTF-8");
    }

    public static JSONArray parse(String json) throws JSONException {
        JSONObject root = new JSONObject(json);
        if (root.getInt("version") != 1) throw new JSONException("Unsupported manager format");
        return root.getJSONArray("forts");
    }

    public static final Uri TEMPLATES = Uri.parse("content://" + MANAGER + ".forts/v1/templates");

    public static boolean available(Context context) {
        android.content.pm.PackageManager pm = context.getPackageManager();
        ProviderInfo provider = pm.resolveContentProvider(URI.getAuthority(), 0);
        if (provider == null) return false;
        if (!MANAGER.equals(provider.packageName) ||
                pm.checkSignatures(context.getPackageName(), MANAGER) != android.content.pm.PackageManager.SIGNATURE_MATCH)
            throw new SecurityException("Manager signature or package mismatch");
        return true;
    }

    public static JSONArray fetch(Context context) throws Exception {
        if (!available(context)) return new JSONArray();
        try (InputStream in = context.getContentResolver().openInputStream(URI)) {
            return parse(read(in));
        }
    }
}
