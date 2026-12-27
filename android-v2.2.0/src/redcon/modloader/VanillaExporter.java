package redcon.modloader;

import android.content.ContentValues;
import android.content.Context;
import android.util.Log;
import java.io.ByteArrayOutputStream;
import java.util.Map;
import java.util.zip.GZIPOutputStream;
import org.json.*;
import redcon.shared.FortStore;

final class VanillaExporter {
    private static final String TAG = "RedconModLoader";

    static void export(Context ctx, Map<String,o3.z0> forts) throws Exception {
        if (ctx == null || forts.isEmpty() || !FortStore.available(ctx)) return;
        JSONObject scenes = new JSONObject();
        for (Map.Entry<String,o3.z0> entry : forts.entrySet()) {
            try {
                JSONObject scene = scene(entry.getValue());
                if (scene != null) scenes.put(entry.getKey(),scene);
            } catch (Exception e) {
                Log.w(TAG,"Skipping template "+entry.getKey()+": "+e);
            }
        }
        if (scenes.length()==0) return;
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (GZIPOutputStream gzip = new GZIPOutputStream(bytes)) {
            gzip.write(scenes.toString().getBytes("UTF-8"));
        }
        if (bytes.size()>400*1024) throw new java.io.IOException("Template cache too large");
        ContentValues data = new ContentValues();
        data.put("scenes",bytes.toByteArray());
        if (ctx.getContentResolver().insert(FortStore.TEMPLATES,data)!=null)
            Log.i(TAG,"Exported "+scenes.length()+" vanilla templates");
    }

    private static JSONObject scene(o3.z0 f) throws Exception {
        o3.z0 grid = f;
        if (f.u<=0 || f.w==null) {
            grid = new o3.z0();
            grid.m = f.m;
            RedconModLoader.compileFortLayout(grid);
        }
        if (grid.u<=0 || grid.v<=0 || grid.w==null || grid.u*grid.v>grid.w.length) return null;
        JSONArray cells=new JSONArray(), rooms=new JSONArray(), towers=new JSONArray();
        JSONArray mounts=new JSONArray(), perks=new JSONArray(), sprites=new JSONArray();
        for(int y=0;y<grid.v;y++){
            StringBuilder row=new StringBuilder();
            for(int x=0;x<grid.u;x++){
                int cell=grid.w[y*grid.u+x];
                row.append(cell>=0 && cell<5 ? ".UWYS".charAt(cell) : '.');
            }
            cells.put(row.toString());
        }
        for(int i=0;f.o!=null && i<f.n && i*5+4<f.o.length;i++){
            int xy=f.o[i*5];
            rooms.put(new JSONArray().put(xy&255).put((xy>>>8)&255)
                .put(RedconGids.name(f.o[i*5+2])).put(f.o[i*5+1]));
        }
        for(int i=0;f.q!=null && i<f.p && i*2+1<f.q.length;i++)
            towers.put(new JSONArray().put(f.q[i*2]).put(RedconGids.name(f.q[i*2+1])));
        if(grid.A!=null) for(int pos:grid.A)
            mounts.put(new JSONArray().put((short)pos-grid.s).put((pos>>16)-grid.t-96));
        if(f.r!=null) for(short id:f.r) if(id>0) perks.put(RedconGids.name(id));
        if(f.m!=null && f.m.u!=null && g3.k.n!=null) for(m3.j item:f.m.u){
            if(item==null || item.d!=94 || item.f==null) continue;
            m3.l n=item.f;
            if(n.n<0 || n.n>=g3.k.n.length || g3.k.n[n.n]==null) continue;
            short[] def=g3.k.n[n.n].a;
            if(def==null || def.length<6) continue;
            // Each frame has its own pivot and atlas rectangle. The scene stores
            // cos(theta) and sin(theta) directly, including negative cosines.
            int frame = n instanceof m3.n ? ((m3.n)n).p : 0;
            int base = 6 * Math.max(0, Math.min(frame, def.length / 6 - 1));
            float tx = n.j + (item.e == null ? 0 : item.e.b);
            float ty = n.k + (item.e == null ? 0 : item.e.c);
            sprites.put(new JSONArray().put(def[base+2]).put(def[base]).put(def[base+1])
                .put(n.h*n.f).put(-n.i*n.g).put(n.i*n.f).put(n.h*n.g)
                .put(tx).put(ty).put(n.e).put(n.l));
        }
        return new JSONObject().put("name",f.d).put("hp",f.g).put("soldiers",f.h)
            .put("ammo",f.i).put("power",f.j).put("ox",grid.s).put("oy",grid.t)
            .put("gw",grid.u).put("gh",grid.v).put("grid",cells).put("rooms",rooms)
            .put("towers",towers).put("turrets",mounts).put("perks",perks).put("sprites",sprites);
    }
}
