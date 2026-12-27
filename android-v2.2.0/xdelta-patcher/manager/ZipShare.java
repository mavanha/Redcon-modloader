package com.bytes14.redconpvp.patcher;

import android.content.*;
import android.database.*;
import android.graphics.*;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import java.io.*;
import java.util.*;
import org.json.*;

public final class ZipShare extends ContentProvider {
    static File folder(Context c){ return new File(c.getCacheDir(),"shared"); }
    static String filename(JSONObject mod) throws JSONException {
        String name=ModLibrary.name(mod).replaceAll("[^a-zA-Z0-9._ -]","_");
        return name.substring(0,Math.min(name.length(),80))+".zip";
    }
    static Intent prepare(Context c,JSONObject mod) throws Exception {
        File root=folder(c);
        if(!root.isDirectory()&&!root.mkdirs())throw new IOException("Cannot create sharing folder");
        File[] cached=root.listFiles();
        if(cached!=null)for(File f:cached)
            if(f.lastModified()<System.currentTimeMillis()-86400000L)f.delete();
        String id=UUID.randomUUID().toString();
        ModLibrary.exportZip(mod,new FileOutputStream(new File(root,id)));
        Uri uri=new Uri.Builder().scheme("content").authority(c.getPackageName()+".exports")
            .appendPath(id).appendPath(filename(mod)).build();
        Intent send=new Intent(Intent.ACTION_SEND).setType("application/zip")
            .putExtra(Intent.EXTRA_STREAM,uri).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        send.setClipData(ClipData.newRawUri("Mod ZIP",uri));
        return Intent.createChooser(send,"Share ZIP");
    }
    private File file(Uri uri){
        List<String> parts=uri.getPathSegments();
        if(parts.size()!=2||!parts.get(0).matches("[a-f0-9-]{36}"))throw new IllegalArgumentException();
        return new File(folder(getContext()),parts.get(0));
    }
    public boolean onCreate(){return true;}
    public String getType(Uri uri){return "application/zip";}
    public ParcelFileDescriptor openFile(Uri uri,String mode)throws FileNotFoundException{
        if(!"r".equals(mode))throw new FileNotFoundException();
        return ParcelFileDescriptor.open(file(uri),ParcelFileDescriptor.MODE_READ_ONLY);
    }
    public Cursor query(Uri uri,String[] columns,String selection,String[] args,String sort){
        File f=file(uri);
        if(columns==null)columns=new String[]{OpenableColumns.DISPLAY_NAME,OpenableColumns.SIZE};
        MatrixCursor cursor=new MatrixCursor(columns);
        MatrixCursor.RowBuilder row=cursor.newRow();
        for(String col:columns){
            if(OpenableColumns.SIZE.equals(col))row.add(f.length());
            else if(OpenableColumns.DISPLAY_NAME.equals(col))row.add(uri.getLastPathSegment());
            else row.add(null);
        }
        return cursor;
    }
    public Uri insert(Uri u,ContentValues v){throw new UnsupportedOperationException();}
    public int delete(Uri u,String s,String[] a){throw new UnsupportedOperationException();}
    public int update(Uri u,ContentValues v,String s,String[] a){throw new UnsupportedOperationException();}

    static Bitmap preview(JSONObject fort){
        JSONArray grid=fort.optJSONArray("grid");
        if(grid==null||grid.length()==0||grid.length()>8)return null;
        int cols=0;
        for(int i=0;i<grid.length();i++)cols=Math.max(cols,grid.optString(i).length());
        if(cols==0||cols>32)return null;
        Bitmap image=Bitmap.createBitmap(640,288,Bitmap.Config.ARGB_8888);
        Canvas canvas=new Canvas(image);canvas.drawColor(0xff202936);
        Paint paint=new Paint();
        int cell=Math.min(600/cols,256/grid.length());
        for(int y=0;y<grid.length();y++){
            String line=grid.optString(y);
            for(int x=0;x<line.length();x++){
                int pos="WUYS".indexOf(line.charAt(x));
                if(pos<0)continue;
                paint.setColor(new int[]{0xffeb8255,0xff43bc91,0xfff0c252,0xff8191a4}[pos]);
                int left=(640-cols*cell)/2+x*cell,top=(288-grid.length()*cell)/2+y*cell;
                canvas.drawRect(left+1,top+1,left+cell-1,top+cell-1,paint);
            }
        }
        return image;
    }
}
