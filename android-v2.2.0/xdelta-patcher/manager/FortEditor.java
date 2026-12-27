package com.bytes14.redconpvp.patcher;

import android.app.*;
import android.os.Bundle;
import android.webkit.*;
import android.widget.Toast;
import java.io.*;
import org.json.*;

public final class FortEditor extends Activity {
    private static final String ROOT="https://editor.invalid/";
    private final Atlas atlas=new Atlas();
    private WebView web;
    private String groupKey(){
        String key=getIntent().getStringExtra("group");
        return key==null?ModLibrary.PERSONAL:key;
    }
    private String initial="", scenes="{}";

    @Override public void onCreate(Bundle b) {
        super.onCreate(b);
        web=new WebView(this);
        android.widget.FrameLayout safeArea = new android.widget.FrameLayout(this);
        safeArea.setBackgroundColor(0xff131316);
        safeArea.addView(web, -1, -1);
        if (android.os.Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            safeArea.setOnApplyWindowInsetsListener((v, insets) -> {
                int types = android.view.WindowInsets.Type.systemBars()
                    | android.view.WindowInsets.Type.displayCutout();
                android.graphics.Insets bars = insets.getInsetsIgnoringVisibility(types);
                int keyboard = insets.getInsets(android.view.WindowInsets.Type.ime()).bottom;
                v.setPadding(bars.left, bars.top, bars.right, Math.max(bars.bottom,keyboard));
                return android.view.WindowInsets.CONSUMED;
            });
        } else {
            safeArea.setFitsSystemWindows(true);
        }
        setContentView(safeArea);
        safeArea.requestApplyInsets();
        WebSettings settings=web.getSettings();
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        web.setWebChromeClient(new WebChromeClient());
        web.setWebViewClient(new WebViewClient(){
            public boolean shouldOverrideUrlLoading(WebView w,WebResourceRequest r){ return true; }
            public WebResourceResponse shouldInterceptRequest(WebView w,WebResourceRequest r) {
                String url=r.getUrl().toString();
                try {
                    if(url.equals(ROOT+"res/sprite0.png") && atlas.image!=null)
                        return new WebResourceResponse("image/webp",null,new ByteArrayInputStream(atlas.image));
                    for(String file:new String[]{"index.html","fort_editor_data.js","mobile.js","fort_tools.js"})
                        if(url.equals(ROOT+file))
                            return new WebResourceResponse(file.endsWith(".js")?"application/javascript":"text/html",
                                "UTF-8",getAssets().open("editor/"+file));
                } catch(IOException ignored){}
                return new WebResourceResponse("text/plain","UTF-8",null);
            }
        });
        web.addJavascriptInterface(new Bridge(),"Library");
        String id=getIntent().getStringExtra("id");
        new Thread(()->{
            try {
                atlas.load(this);
                scenes=FortProvider.scenes(this);
                if(id!=null) {
                    JSONArray rows=ModLibrary.load(this).find(groupKey()).getJSONArray("forts");
                    for(int i=0;i<rows.length();i++){
                        JSONObject row=rows.getJSONObject(i);
                        if(id.equals(row.getString("id"))) initial=row.getJSONObject("fort").toString();
                    }
                    if(initial.isEmpty()) throw new IOException("Fort no longer exists");
                }
                runOnUiThread(()->{
                    if(!isDestroyed() && !isFinishing()) web.loadUrl(ROOT+"index.html");
                });
            } catch(Exception e){ runOnUiThread(()->{message(e.toString());finish();}); }
        }).start();
    }

    private void message(String text){ Toast.makeText(this,text,Toast.LENGTH_LONG).show(); }
    private byte[] pendingPng;
    protected void onActivityResult(int request,int result,android.content.Intent data){
        super.onActivityResult(request,result,data);
        if(request!=71)return;
        byte[] image=pendingPng;pendingPng=null;
        if(result!=RESULT_OK || data==null || data.getData()==null)return;
        if(image==null){message("Reopen the editor and export again");return;}
        new Thread(()->{
            try(OutputStream out=getContentResolver().openOutputStream(data.getData(),"wt")){
                out.write(image);
                runOnUiThread(()->message("Preview saved"));
            }catch(Exception e){runOnUiThread(()->message(e.toString()));}
        }).start();
    }
    private final class Bridge {
        @JavascriptInterface public void png(String encoded){
            if(encoded.length()>4000000)return;
            byte[] image=android.util.Base64.decode(encoded,android.util.Base64.DEFAULT);
            runOnUiThread(()->{
                if(pendingPng!=null)return;
                pendingPng=image;
                startActivityForResult(new android.content.Intent(android.content.Intent.ACTION_CREATE_DOCUMENT)
                    .addCategory(android.content.Intent.CATEGORY_OPENABLE).setType("image/png")
                    .putExtra(android.content.Intent.EXTRA_TITLE,"fort-preview.png"),71);
            });
        }
        @JavascriptInterface public String draftKey(){
            String id=getIntent().getStringExtra("id");
            return groupKey()+"|"+(id==null?"new":"edit:"+id);
        }
        @JavascriptInterface public String scenes(){ return scenes; }
        @JavascriptInterface public String initial(){ return initial; }
        @JavascriptInterface public String rects(){ return atlas.rects==null?"[]":atlas.rects.toString(); }
        @JavascriptInterface public void save(String json){
            runOnUiThread(()->{
                if(isDestroyed() || isFinishing()) return;
                try {
                    JSONObject fort=new JSONObject(json);
                    String id=Batch.id(fort);
                    ModLibrary lib=ModLibrary.load(FortEditor.this);
                    JSONObject group=lib.find(groupKey());
                    JSONArray rows=group.getJSONArray("forts");
                    JSONObject match=null;
                    for(int i=0;i<rows.length();i++){
                        JSONObject row=rows.getJSONObject(i);
                        if(id.equals(row.getString("id"))) match=row;
                    }
                    boolean replace=match!=null;
                    if(!replace){
                        match=new JSONObject().put("id",id).put("enabled",true);
                        rows.put(match);
                    }
                    match.put("fort",fort);
                    new AlertDialog.Builder(FortEditor.this).setTitle(replace?"Replace fort?":"Add fort?")
                        .setMessage(ModLibrary.name(group)+" / "+id+"\nRestart REDMOD to apply changes.")
                        .setNegativeButton("Cancel",null).setPositiveButton("Save",(d,w)->{
                            try { lib.save(FortEditor.this); message("Saved "+id); web.evaluateJavascript("window.editorHistory?.discard()",result->finish()); }
                            catch(Exception e){ message(e.toString()); }
                        }).show();
                } catch(Exception e){ message(e.toString()); }
            });
        }
    }
    @Override public void onBackPressed(){
        web.evaluateJavascript("document.querySelector('dialog[open]') ? (document.querySelector('dialog[open]').close(),true) : false",closed->{
            if("true".equals(closed)||isFinishing()||isDestroyed())return;
            new AlertDialog.Builder(this).setMessage("Leave the editor?").setNegativeButton("Stay",null)
                .setNeutralButton("Discard",(d,w)->web.evaluateJavascript("window.editorHistory?.discard()",r->finish()))
                .setPositiveButton("Keep draft",(d,w)->web.evaluateJavascript("window.editorHistory?.writeDraft()",r->finish())).show();
        });
    }
    @Override protected void onDestroy(){ web.destroy(); super.onDestroy(); }
}
