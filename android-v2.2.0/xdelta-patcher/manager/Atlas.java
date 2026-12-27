package com.bytes14.redconpvp.patcher;

import android.content.Context;
import java.io.*;
import java.util.zip.*;
import org.json.*;

final class Atlas {
    byte[] image;
    JSONArray rects;
    private static byte[] unpack(InputStream in) throws IOException {
        new DataInputStream(in).readLong();
        try (InflaterInputStream z=new InflaterInputStream(in)) {
            ByteArrayOutputStream out=new ByteArrayOutputStream();
            byte[] buf=new byte[8192];
            for(int n;(n=z.read(buf))!=-1;) {
                if(out.size()+n>16*1024*1024) throw new IOException("Unexpected atlas size");
                out.write(buf,0,n);
            }
            return out.toByteArray();
        }
    }
    private static DataInputStream find(byte[] data,String key,boolean last) throws IOException {
        String raw=new String(data,"ISO-8859-1");
        int i=last?raw.lastIndexOf(key):raw.indexOf(key);
        if(i<0) throw new IOException("Missing atlas entry");
        int start=i+key.length();
        return new DataInputStream(new ByteArrayInputStream(data,start,data.length-start));
    }
    private static byte[] chunk(ZipFile apk,String name,DataInputStream meta) throws IOException {
        int offset=meta.readInt(),size=meta.readInt();
        if(offset<0 || size<1 || size>16*1024*1024) throw new IOException("Invalid asset range");
        try(DataInputStream in=new DataInputStream(apk.getInputStream(apk.getEntry("assets/"+name)))) {
            if(in.skipBytes(offset)!=offset) throw new EOFException();
            byte[] result=new byte[size];
            in.readFully(result);
            return result;
        }
    }
    void load(Context context) throws Exception {
        for(String pkg:new String[]{"net.hexage.redcon","net.hexage.redmod"}) {
            try(ZipFile apk=new ZipFile(context.getPackageManager().getApplicationInfo(pkg,0).sourceDir)) {
                if(apk.getEntry("assets/mf")==null) continue;
                byte[] mf=unpack(apk.getInputStream(apk.getEntry("assets/mf")));
                byte[] img=chunk(apk,"tx.pk",find(mf,"\0\010sprite00",false));
                byte[] atlas=chunk(apk,"rs.pk",find(mf,"\0\005atlas\0\004.rsc",true));
                DataInputStream in=find(unpack(new ByteArrayInputStream(atlas)),"\0\006sprite",false);
                in.readShort();
                in.skipBytes(4*in.readUnsignedShort());
                int count=in.readUnsignedShort();
                JSONArray all=new JSONArray();
                for(int i=0;i<count;i++){
                    in.readShort();
                    all.put(new JSONArray().put(in.readUnsignedShort()).put(in.readUnsignedShort())
                            .put(in.readUnsignedShort()).put(in.readUnsignedShort()));
                }
                image=img;
                rects=all;
                return;
            } catch(Exception e) { android.util.Log.w("FortEditor","No preview from "+pkg,e); }
        }
    }
}
