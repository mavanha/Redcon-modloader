package com.bytes14.redconpvp.patcher;

import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import java.io.*;
import java.util.*;
import java.util.zip.*;
import org.json.*;
import redcon.shared.FortStore;

final class Batch {
    private final Map<String,JSONObject> manifests=new LinkedHashMap<>();
    private final Map<String,Map<String,JSONObject>> packs=new LinkedHashMap<>();
    private int archive;
    int added, matches, newMods;
    String destination=ModLibrary.PERSONAL;
    private final ContentResolver resolver;
    private int remaining = 16 * 1024 * 1024, entries;
    int skipped;
    final StringBuilder review=new StringBuilder();
    JSONObject sample;
    boolean updating;
    static String description(JSONObject meta){
        String details=meta.optString("author","")+"  v"+meta.optString("version","?")+"  ·  "+meta.optString("compatibility","Compatibility unspecified");
        return details.trim()+"\n"+meta.optString("description","");
    }
    Batch(ContentResolver r) { resolver = r; }

    static String id(JSONObject fort) throws JSONException {
        Object key = fort.opt(fort.has("target") ? "target" : "id");
        if (!(key instanceof String) || ((String)key).trim().isEmpty())
            throw new JSONException("Expected a fort with target or id");
        return (String)key;
    }

    private void count() throws IOException {
        if (++entries > 4096) throw new IOException("Too many entries. Select a smaller folder or ZIP.");
    }

    private void read(String path, InputStream in) throws Exception {
        String name = path.toLowerCase(Locale.ROOT);
        boolean json = name.endsWith(".json") && !name.contains("__macosx/");
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        byte[] buf = new byte[8192];
        for (int n; (n=in.read(buf))!=-1;) {
            remaining -= n;
            if (remaining < 0) throw new IOException("Import exceeds 16 MiB uncompressed");
            if (json) bytes.write(buf,0,n);
        }
        if (!json) return;
        try {
            JSONObject obj = new JSONObject(bytes.toString("UTF-8"));
            if (name.endsWith("/mod.json")) {
                if(obj.has("enabled")) obj.getBoolean("enabled");
                manifests.put(path.substring(0,path.lastIndexOf('/')+1),obj);
                return;
            }
            String key = id(obj);
            int slash=path.lastIndexOf('/');
            String root=path.substring(0,slash+1);
            boolean disabled=name.endsWith("/disabled-forts/"+name.substring(slash+1));
            if(disabled || name.substring(0,slash).endsWith("/forts"))
                root=path.substring(0,path.lastIndexOf('/',slash-1)+1);
            Map<String,JSONObject> pack=packs.computeIfAbsent(root,x->new LinkedHashMap<>());
            if(pack.containsKey(key)){ skipped++; return; }
            pack.put(key,new JSONObject().put("id",key).put("enabled",!disabled).put("fort",obj));
        } catch (JSONException invalid) { skipped++; }
    }

    void file(Uri uri) throws Exception {
        if (!"content".equals(uri.getScheme())) throw new IOException("Choose a local document");
        try (BufferedInputStream in = new BufferedInputStream(resolver.openInputStream(uri))) {
            in.mark(4);
            boolean zip = in.read()=='P' && in.read()=='K';
            in.reset();
            if (!zip) { count(); read("loose/fort.json",in); return; }
            String prefix="zip"+(++archive)+"/";
            try (ZipInputStream z = new ZipInputStream(in)) {
                for (ZipEntry e; (e=z.getNextEntry())!=null;) {
                    count();
                    read(prefix+e.getName().replace((char)92,'/'),z);
                }
            }
        }
    }

    void folder(Uri tree,String parent,String path,int depth) throws Exception {
        if (depth>8) throw new IOException("Choose a more specific folder");
        Uri children=DocumentsContract.buildChildDocumentsUriUsingTree(tree,parent);
        String[] fields={Document.COLUMN_DOCUMENT_ID,Document.COLUMN_DISPLAY_NAME,Document.COLUMN_MIME_TYPE};
        try (Cursor c=resolver.query(children,fields,null,null,null)) {
            if(c==null) throw new IOException("Cannot list folder");
            while(c.moveToNext()) {
                count();
                String key=c.getString(0), name=path+c.getString(1);
                if(Document.MIME_TYPE_DIR.equals(c.getString(2))) folder(tree,key,name+"/",depth+1);
                else if(name.toLowerCase(Locale.ROOT).endsWith(".json")) {
                    try(InputStream in=resolver.openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree,key))) {
                        read(name,in);
                    }
                }
            }
        }
    }

    void merge(ModLibrary lib,boolean replace) throws Exception {
        added=matches=newMods=0;
        review.setLength(0);
        updating=false;
        for(String path:packs.keySet()){
            JSONObject meta=manifests.get(path);
            JSONObject group=null;
            if(path.equals("loose/") || (meta==null && !destination.equals(ModLibrary.PERSONAL))){
                group=lib.find(destination);
            } else {
                if(meta==null) meta=new JSONObject();
                String folder=new File(path).getName();
                String name=meta.optString("name","").trim();
                if(name.isEmpty()) name=folder.isEmpty() || folder.matches("zip[0-9]+")?"Imported forts":folder;
                meta.put("name",name);
                String identity=meta.optString("id","").trim();
                for(JSONObject mod:lib.mods){
                    if(ModLibrary.PERSONAL.equals(mod.getString("key"))) continue;
                    JSONObject existing=mod.getJSONObject("manifest");
                    boolean same=identity.isEmpty()
                        ? existing.optString("id","").isEmpty() && name.equalsIgnoreCase(ModLibrary.name(mod))
                          && existing.optString("author","").equalsIgnoreCase(meta.optString("author",""))
                        : identity.equals(existing.optString("id",""));
                    if(same){group=mod;break;}
                }
                if(group==null){
                    group=ModLibrary.group(UUID.randomUUID().toString(),meta,new JSONArray());
                    lib.mods.add(group);
                    newMods++;
                } else if(replace){
                    meta.put("enabled",group.getJSONObject("manifest").optBoolean("enabled",true));
                    group.put("manifest",meta);
                }
            }
            JSONObject installed=group.getJSONObject("manifest");
            if(meta!=null && installed!=meta){
                updating=true;
                review.append("Installed v").append(installed.optString("version","?")).append(" → incoming ");
            }
            review.append(ModLibrary.name(group)).append(" (").append(packs.get(path).size()).append(")\n");
            if(meta!=null)review.append(description(meta)).append("\n");
            review.append("\n");
            if(sample==null)sample=packs.get(path).values().iterator().next().getJSONObject("fort");
            JSONArray rows=group.getJSONArray("forts");
            Map<String,JSONObject> existing=new HashMap<>();
            for(int i=0;i<rows.length();i++)existing.put(rows.getJSONObject(i).getString("id"),rows.getJSONObject(i));
            for(JSONObject row:packs.get(path).values()){
                JSONObject prev=existing.get(row.getString("id"));
                if(prev==null){rows.put(row);added++;}
                else {
                    matches++;
                    if(replace)prev.put("fort",row.getJSONObject("fort"));
                }
            }
        }
        lib.resolve();
    }
}
