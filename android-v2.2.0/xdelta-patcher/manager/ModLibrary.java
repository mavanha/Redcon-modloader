package com.bytes14.redconpvp.patcher;

import android.content.Context;
import android.util.AtomicFile;
import java.io.*;
import java.util.*;
import java.util.zip.*;
import org.json.*;
import redcon.shared.FortStore;

/** The ordered library is private. Only resolved, active forts reach the v1 loader. */
final class ModLibrary {
    static final String PERSONAL = "personal";
    static final int LIMIT = 16 * 1024 * 1024;
    final List<JSONObject> mods = new ArrayList<>();
    final Map<String,String> winners = new LinkedHashMap<>();
    final Map<String,List<String>> conflicts = new LinkedHashMap<>();

    static JSONObject group(String key, JSONObject metadata, JSONArray forts) throws JSONException {
        return new JSONObject().put("key",key).put("manifest",metadata).put("forts",forts);
    }

    static JSONObject create(String name) throws JSONException {
        return group(UUID.randomUUID().toString(), new JSONObject().put("name",name)
                .put("version","1.0").put("enabled",true),new JSONArray());
    }

    JSONObject find(String key) throws JSONException {
        for(JSONObject mod:mods) if(key.equals(mod.getString("key"))) return mod;
        throw new JSONException("Mod no longer exists");
    }

    static String name(JSONObject mod) throws JSONException {
        return mod.getJSONObject("manifest").getString("name");
    }

    static String read(InputStream in) throws IOException {
        if(in==null) throw new IOException("Cannot open file");
        ByteArrayOutputStream bytes=new ByteArrayOutputStream();
        byte[] buf=new byte[8192];
        for(int n;(n=in.read(buf))!=-1;){
            if(bytes.size()+n>LIMIT) throw new IOException("Library exceeds 16 MiB");
            bytes.write(buf,0,n);
        }
        return bytes.toString("UTF-8");
    }

    static ModLibrary restore(String text) throws Exception {
        JSONObject root=new JSONObject(text);
        if(root.getInt("redmodLibrary")!=2) throw new JSONException("Choose a REDMOD library backup");
        JSONArray groups=root.getJSONArray("mods");
        ModLibrary lib=new ModLibrary();
        Set<String> keys=new HashSet<>();
        for(int i=0;i<groups.length();i++){
            JSONObject mod=groups.getJSONObject(i);
            String key=mod.getString("key");
            if(key.isEmpty() || !keys.add(key) || name(mod).trim().isEmpty())
                throw new JSONException("Invalid or duplicate mod");
            if(mod.getJSONObject("manifest").has("enabled")) mod.getJSONObject("manifest").getBoolean("enabled");
            JSONArray rows=mod.getJSONArray("forts");
            Set<String> ids=new HashSet<>();
            for(int j=0;j<rows.length();j++){
                JSONObject row=rows.getJSONObject(j);
                String id=Batch.id(row.getJSONObject("fort"));
                if(!id.equals(row.getString("id")) || !ids.add(id)) throw new JSONException("Invalid fort "+id);
                row.getBoolean("enabled");
            }
            lib.mods.add(mod);
        }
        if(!keys.contains(PERSONAL)) throw new JSONException("Missing personal library");
        lib.resolve();
        return lib;
    }

    private static AtomicFile file(Context c){
        return new AtomicFile(new File(c.getFilesDir(),"mods-v2.json"));
    }

    static synchronized ModLibrary load(Context c) throws Exception {
        AtomicFile current=file(c);
        if(current.getBaseFile().exists()){
            try(InputStream in=current.openRead()){ return restore(read(in)); }
        }
        AtomicFile old=new AtomicFile(new File(c.getFilesDir(),"forts-v1.json"));
        JSONArray rows=new JSONArray();
        if(old.getBaseFile().exists()){
            try(InputStream in=old.openRead()){ rows=FortStore.parse(FortStore.read(in)); }
        }
        ModLibrary lib=new ModLibrary();
        lib.mods.add(group(PERSONAL,new JSONObject().put("name","My forts").put("enabled",true),rows));
        lib.resolve();
        return lib;
    }

    byte[] resolve() throws Exception {
        winners.clear();
        conflicts.clear();
        JSONArray active=new JSONArray();
        for(JSONObject mod:mods){
            if(!mod.getJSONObject("manifest").optBoolean("enabled",true)) continue;
            JSONArray rows=mod.getJSONArray("forts");
            for(int i=0;i<rows.length();i++){
                JSONObject row=rows.getJSONObject(i);
                if(!row.getBoolean("enabled")) continue;
                String id=row.getString("id"),key=mod.getString("key");
                String first=winners.putIfAbsent(id,key);
                if(first==null) active.put(row);
                else conflicts.computeIfAbsent(id,x->new ArrayList<>(Collections.singletonList(first))).add(key);
            }
        }
        byte[] data=new JSONObject().put("version",1).put("forts",active).toString().getBytes("UTF-8");
        if(data.length>FortStore.LIMIT) throw new IOException("Enabled forts exceed 4 MiB. Disable a mod first.");
        return data;
    }

    byte[] backup() throws Exception {
        byte[] data=new JSONObject().put("redmodLibrary",2).put("mods",new JSONArray(mods)).toString().getBytes("UTF-8");
        if(data.length>LIMIT) throw new IOException("Library exceeds 16 MiB");
        return data;
    }

    private static void write(AtomicFile file,byte[] data) throws IOException {
        FileOutputStream out=file.startWrite();
        try { out.write(data); out.getFD().sync(); file.finishWrite(out); }
        catch(IOException e){ file.failWrite(out); throw e; }
    }

    void save(Context c) throws Exception {
        synchronized(ModLibrary.class){
            resolve();
            write(file(c),backup());
        }
    }

    static synchronized android.os.ParcelFileDescriptor snapshot(Context c) throws Exception {
        AtomicFile cache=new AtomicFile(new File(c.getCacheDir(),"active-forts.json"));
        write(cache,load(c).resolve());
        return android.os.ParcelFileDescriptor.open(cache.getBaseFile(),android.os.ParcelFileDescriptor.MODE_READ_ONLY);
    }

    static int moveRows(JSONObject source,JSONObject target,boolean[] selected) throws JSONException {
        JSONArray from=source.getJSONArray("forts"),to=target.getJSONArray("forts");
        Set<String> taken=new HashSet<>();
        for(int i=0;i<to.length();i++)taken.add(to.getJSONObject(i).getString("id"));
        JSONArray keep=new JSONArray();
        int moved=0;
        for(int i=0;i<from.length();i++){
            JSONObject row=from.getJSONObject(i);
            if(selected[i] && taken.add(row.getString("id"))){to.put(row);moved++;}
            else keep.put(row);
        }
        source.put("forts",keep);
        return moved;
    }

    static void exportZip(JSONObject mod,OutputStream stream) throws Exception {
        try(ZipOutputStream zip=new ZipOutputStream(stream)){
            entry(zip,"mod.json",mod.getJSONObject("manifest"));
            JSONArray rows=mod.getJSONArray("forts");
            if(rows.length()>0){
                android.graphics.Bitmap thumb=ZipShare.preview(rows.getJSONObject(0).getJSONObject("fort"));
                if(thumb!=null){
                    zip.putNextEntry(new ZipEntry("preview.png"));
                    thumb.compress(android.graphics.Bitmap.CompressFormat.PNG,100,zip);
                    zip.closeEntry();
                    thumb.recycle();
                }
            }
            for(int i=0;i<rows.length();i++){
                JSONObject row=rows.getJSONObject(i);
                String folder=row.getBoolean("enabled")?"forts/":"disabled-forts/";
                String slug=row.getString("id").replaceAll("[^A-Za-z0-9_-]","_");
                entry(zip,folder+String.format(Locale.ROOT,"%04d_",i)+slug.substring(0,Math.min(slug.length(),80))+".json",row.getJSONObject("fort"));
            }
        }
    }

    static void entry(ZipOutputStream out,String path,JSONObject obj) throws Exception {
        out.putNextEntry(new ZipEntry(path));
        out.write(obj.toString().getBytes("UTF-8"));
        out.closeEntry();
    }
}
