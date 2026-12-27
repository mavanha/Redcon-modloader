package com.bytes14.redconpvp.patcher;

import android.app.*;
import android.content.*;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
import org.json.*;

public final class FortManager extends Activity {
    private static final int IMPORT=1,FOLDER=2,EXPORT=3,BACKUP=4,RESTORE=5;
    private LinearLayout list;
    private ScrollView scroll;
    private String selected,exportKey;
    private ModLibrary lib;
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private interface Action { void run() throws Exception; }
    private void attempt(Action a){
        try {a.run();} catch(Exception e){error(e);}
    }
    private void error(Exception e){
        new AlertDialog.Builder(this).setTitle("Mod manager").setMessage(e.getMessage()==null?e.toString():e.getMessage())
            .setPositiveButton("OK",null).show();
    }
    private void confirm(String title,String message,String label,Action action){
        new AlertDialog.Builder(this).setTitle(title).setMessage(message).setNegativeButton("Cancel",null)
            .setPositiveButton(label,(d,w)->attempt(action)).show();
    }
    private LinearLayout row(LinearLayout parent){
        LinearLayout line=new LinearLayout(this);
        line.setGravity(Gravity.CENTER_VERTICAL);
        parent.addView(line);
        return line;
    }
    private Button button(LinearLayout parent,String text,Action action){
        Button b=new Button(this);
        b.setText(text);b.setAllCaps(false);b.setTextSize(14);
        b.setMinWidth(0);b.setMinimumWidth(0);
        b.setOnClickListener(v->attempt(action));
        if(parent.getOrientation()==LinearLayout.HORIZONTAL)parent.addView(b,new LinearLayout.LayoutParams(0,-2,1));
        else parent.addView(b,new LinearLayout.LayoutParams(-1,-2));
        return b;
    }
    private TextView label(LinearLayout parent,String text,int size){
        TextView t=new TextView(this);t.setText(text);t.setTextSize(size);t.setPadding(dp(6),dp(5),dp(6),dp(5));
        parent.addView(t);
        return t;
    }

    public void onCreate(Bundle b){
        super.onCreate(b);
        if(b!=null){selected=b.getString("selected");exportKey=b.getString("export");}
        scroll=new ScrollView(this);
        list=new LinearLayout(this);
        list.setFocusableInTouchMode(true);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(dp(14),dp(16),dp(14),dp(24));
        scroll.addView(list);
        scroll.setFitsSystemWindows(true);
        setContentView(scroll);
    }
    protected void onSaveInstanceState(Bundle b){
        b.putString("selected",selected);b.putString("export",exportKey);super.onSaveInstanceState(b);
    }
    protected void onResume(){super.onResume();refresh();}
    public void onBackPressed(){if(selected!=null)open(null);else super.onBackPressed();}
    private void open(String key){selected=key;refresh();scroll.scrollTo(0,0);}
    private void commit() throws Exception {
        try {lib.save(this);} finally {refresh();}
    }
    private void refresh(){
        list.removeAllViews();
        attempt(()->{
            lib=ModLibrary.load(this);
            if(selected==null)home();else detail(lib.find(selected));
        });
    }

    private void home() throws Exception {
        label(list,"My mods",25);
        label(list,lib.winners.size()+" active forts  ·  Higher mods win conflicts. Manual files take priority. Restart REDMOD after changes.",14);
        LinearLayout top=row(list);
        button(top,"New mod",()->metadata(null));
        button(top,"New fort",()->edit(ModLibrary.PERSONAL,null));
        button(top,"Import",this::imports);
        LinearLayout tools=row(list);
        button(tools,"Backup",()->create(BACKUP,"redmod-library.json","application/json"));
        button(tools,"Restore",()->pick(RESTORE));
        button(tools,"Conflicts ("+lib.conflicts.size()+")",this::conflicts);
        for(int i=0;i<lib.mods.size();i++){
            final int index=i;
            JSONObject mod=lib.mods.get(i),meta=mod.getJSONObject("manifest");
            String key=mod.getString("key");
            JSONArray rows=mod.getJSONArray("forts");
            int active=0,shadowed=0;
            for(int j=0;j<rows.length();j++){
                JSONObject r=rows.getJSONObject(j);
                if(!meta.optBoolean("enabled",true)||!r.getBoolean("enabled"))continue;
                if(key.equals(lib.winners.get(r.getString("id"))))active++;else shadowed++;
            }
            View rule=new View(this);rule.setBackgroundColor(0x302a3642);list.addView(rule,new LinearLayout.LayoutParams(-1,dp(1)));
            LinearLayout header=row(list);
            Switch toggle=new Switch(this);
            toggle.setChecked(meta.optBoolean("enabled",true));
            toggle.setText((index+1)+".  "+ModLibrary.name(mod));
            toggle.setTextSize(18);toggle.setMinHeight(dp(50));
            toggle.setOnCheckedChangeListener((v,on)->attempt(()->{meta.put("enabled",on);commit();}));
            header.addView(toggle,new LinearLayout.LayoutParams(0,-2,1));
            String info=meta.optString("author","")+(meta.has("version")?"  v"+meta.optString("version"):"");
            if(!info.trim().isEmpty())label(list,info.trim(),13);
            label(list,active+" / "+rows.length()+" active"+(shadowed>0?"  ·  "+shadowed+" overridden":""),14);
            LinearLayout actions=row(list);
            button(actions,"Manage",()->open(key));
            button(actions,"↑",()->move(index,-1)).setEnabled(i>0);
            button(actions,"↓",()->move(index,1)).setEnabled(i+1<lib.mods.size());
            button(actions,"Export",()->export(mod));
        }
    }

    private void move(int i,int delta) throws Exception {
        Collections.swap(lib.mods,i,i+delta);commit();
    }
    private void conflicts() throws Exception {
        StringBuilder text=new StringBuilder("First listed mod wins each active ID. Disabled entries are ignored.\n");
        for(Map.Entry<String,List<String>> e:lib.conflicts.entrySet()){
            text.append("\n").append(e.getKey()).append("\n");
            for(String key:e.getValue())text.append("  ").append(lib.mods.indexOf(lib.find(key))+1)
                .append(". ").append(ModLibrary.name(lib.find(key))).append("\n");
        }
        new AlertDialog.Builder(this).setTitle("Conflicting forts").setMessage(text).setPositiveButton("OK",null).show();
    }
    private void metadata(JSONObject existing) throws Exception {
        JSONObject mod=existing==null?ModLibrary.create(""):existing;
        JSONObject meta=mod.getJSONObject("manifest");
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        form.setPadding(dp(20),0,dp(20),0);
        String[] fields={"name","author","version","description","compatibility"};
        EditText[] inputs=new EditText[fields.length];
        for(int i=0;i<fields.length;i++){
            EditText input=new EditText(this);inputs[i]=input;
            label(form,fields[i],13);
            input.setHint(fields[i].equals("compatibility")?"e.g. Android 2.2.0, PC 2.2.0":fields[i]);input.setText(meta.optString(fields[i],""));form.addView(input);
        }
        ScrollView box=new ScrollView(this);box.addView(form);
        new AlertDialog.Builder(this).setTitle(existing==null?"New mod":"Mod details").setView(box)
            .setNegativeButton("Cancel",null).setPositiveButton("Save",(d,w)->attempt(()->{
                String name=inputs[0].getText().toString().trim();
                if(name.isEmpty())throw new IOException("Enter a name");
                for(JSONObject other:lib.mods)if(other!=existing && name.equalsIgnoreCase(ModLibrary.name(other)))
                    throw new IOException("Choose a different mod name");
                for(int i=0;i<fields.length;i++)meta.put(fields[i],inputs[i].getText().toString().trim());
                if(existing==null){lib.mods.add(mod);selected=mod.getString("key");}
                commit();
            })).show();
    }
    private void edit(String key,String id){
        startActivity(new Intent(this,FortEditor.class).putExtra("group",key).putExtra("id",id));
    }
    private void detail(JSONObject mod) throws Exception {
        String key=mod.getString("key");
        JSONArray rows=mod.getJSONArray("forts");
        LinearLayout nav=row(list);
        button(nav,"← My mods",()->open(null));
        button(nav,"Details",()->metadata(mod));
        button(nav,"Export ZIP",()->export(mod));
        label(list,ModLibrary.name(mod),22);
        button(list,"Share ZIP",()->{
            new Thread(()->{
                try{
                    Intent chooser=ZipShare.prepare(this,mod);
                    runOnUiThread(()->attempt(()->startActivity(chooser)));
                }catch(Exception e){runOnUiThread(()->error(e));}
            }).start();
        });
        JSONObject meta=mod.getJSONObject("manifest");
        if(!meta.optBoolean("enabled",true))label(list,"This mod is disabled",15);
        label(list,Batch.description(meta),14);
        LinearLayout actions=row(list);
        button(actions,"New fort",()->edit(key,null));
        button(actions,"Import",this::imports);
        button(actions,"Move",()->chooseRows(mod)).setEnabled(rows.length()>0);
        if(!key.equals(ModLibrary.PERSONAL))button(actions,"Delete mod",()->confirm("Delete mod?",
            "Remove "+ModLibrary.name(mod)+" and all "+rows.length()+" managed forts?","Delete",()->{
                lib.mods.remove(mod);selected=null;commit();
            }));
        EditText search=new EditText(this);search.setHint("Search "+rows.length()+" forts by name or ID");
        search.setSingleLine(true);list.addView(search);
        LinearLayout results=new LinearLayout(this);results.setOrientation(LinearLayout.VERTICAL);list.addView(results);
        for(int i=0;i<rows.length();i++){
            int index=i;
            JSONObject r=rows.getJSONObject(i);
            String id=r.getString("id"),name=r.getJSONObject("fort").optString("name","");
            LinearLayout line=row(results);line.setTag((name+" "+id).toLowerCase(Locale.ROOT));
            CheckBox check=new CheckBox(this);
            String winner=lib.winners.get(id);
            check.setText((name.isEmpty()?"":name+"\n")+id+
                (winner!=null && !key.equals(winner) && r.getBoolean("enabled") && meta.optBoolean("enabled",true)
                    ?"\nOverridden by "+ModLibrary.name(lib.find(winner)):""));
            check.setChecked(r.getBoolean("enabled"));
            check.setOnCheckedChangeListener((v,on)->attempt(()->{
                r.put("enabled",on);
                try {lib.save(this);} catch(Exception e){refresh();throw e;}
            }));
            line.addView(check,new LinearLayout.LayoutParams(0,-2,4));
            button(line,"Edit",()->edit(key,id));
            button(line,"×",()->confirm("Remove fort?",id,"Remove",()->{rows.remove(index);commit();})).setContentDescription("Remove "+id);
        }
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void afterTextChanged(android.text.Editable s){}
            public void onTextChanged(CharSequence s,int start,int before,int count){
                String query=s.toString().toLowerCase(Locale.ROOT).trim();
                for(int i=0;i<results.getChildCount();i++){
                    View v=results.getChildAt(i);
                    v.setVisibility(v.getTag().toString().contains(query)?View.VISIBLE:View.GONE);
                }
            }
        });
    }
    private void chooseRows(JSONObject mod) throws Exception {
        JSONArray rows=mod.getJSONArray("forts");
        String[] names=new String[rows.length()];
        boolean[] chosen=new boolean[rows.length()];
        for(int i=0;i<names.length;i++)names[i]=rows.getJSONObject(i).getString("id");
        AlertDialog picker=new AlertDialog.Builder(this).setTitle("Move forts")
            .setMultiChoiceItems(names,chosen,(d,i,on)->chosen[i]=on)
            .setNegativeButton("Cancel",null).setNeutralButton("Select all",null)
            .setPositiveButton("Next",(d,w)->attempt(()->chooseDestination(mod,chosen))).show();
        Button all=picker.getButton(AlertDialog.BUTTON_NEUTRAL);
        all.setOnClickListener(v->{
            boolean select=picker.getListView().getCheckedItemCount()!=names.length;
            Arrays.fill(chosen,select);
            for(int i=0;i<chosen.length;i++)picker.getListView().setItemChecked(i,select);
            all.setText(select?"Clear all":"Select all");
        });
    }

    private void chooseDestination(JSONObject source,boolean[] chosen) throws Exception {
        int count=0;
        for(boolean on:chosen)if(on)count++;
        if(count==0)return;
        final int total=count;
        List<JSONObject> targets=new ArrayList<>(lib.mods);
        targets.remove(source);
        String[] labels=new String[targets.size()+1];
        labels[0]="Create new mod";
        for(int i=0;i<targets.size();i++)labels[i+1]=ModLibrary.name(targets.get(i));
        new AlertDialog.Builder(this).setTitle("Move "+total+" forts to…")
            .setItems(labels,(d,i)->attempt(()->{
                if(i==0){
                    EditText input=new EditText(this);input.setHint("Mod name");
                    new AlertDialog.Builder(this).setTitle("New mod").setView(input)
                        .setNegativeButton("Cancel",null).setPositiveButton("Create and move",(dialog,w)->attempt(()->{
                            String name=input.getText().toString().trim();
                            if(name.isEmpty())throw new IOException("Enter a name");
                            for(JSONObject mod:lib.mods)if(name.equalsIgnoreCase(ModLibrary.name(mod)))
                                throw new IOException("Choose a different mod name");
                            JSONObject target=ModLibrary.create(name);
                            lib.mods.add(target);
                            ModLibrary.moveRows(source,target,chosen);
                            commit();
                        })).show();
                } else {
                    JSONObject target=targets.get(i-1);
                    confirm("Move to "+ModLibrary.name(target)+"?","Matching IDs will stay in the original group. The destination switch and priority will apply.","Move",()->{
                        int moved=ModLibrary.moveRows(source,target,chosen);
                        commit();
                        Toast.makeText(this,moved+" moved, "+(total-moved)+" skipped",Toast.LENGTH_LONG).show();
                    });
                }
            })).setNegativeButton("Cancel",null).show();
    }

    private void imports(){
        new AlertDialog.Builder(this).setTitle("Import mods or forts")
            .setItems(new String[]{"JSON files or ZIPs","Mod folder"},(d,i)->pick(i==0?IMPORT:FOLDER)).show();
    }
    private void pick(int code){
        Intent intent=code==FOLDER?new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
            :new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("*/*").putExtra(Intent.EXTRA_ALLOW_MULTIPLE,code==IMPORT);
        startActivityForResult(intent,code);
    }
    private void create(int code,String filename,String mime){
        startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
            .setType(mime).putExtra(Intent.EXTRA_TITLE,filename),code);
    }
    private void export(JSONObject mod) throws Exception {
        exportKey=mod.getString("key");
        create(EXPORT,ModLibrary.name(mod).replaceAll("[^a-zA-Z0-9._ -]","_")+".zip","application/zip");
    }
    private void review(Batch batch,ModLibrary incoming) throws Exception {
        int added=batch.added,matches=batch.matches;
        ScrollView scrollBox=new ScrollView(this);
        LinearLayout summary=new LinearLayout(this);
        summary.setPadding(dp(16),0,dp(16),0);summary.setOrientation(LinearLayout.VERTICAL);scrollBox.addView(summary);
        if(batch.sample!=null){
            android.graphics.Bitmap thumb=ZipShare.preview(batch.sample);
            if(thumb!=null){
                ImageView image=new ImageView(this);image.setImageBitmap(thumb);
                summary.addView(image,new LinearLayout.LayoutParams(-1,dp(110)));
                label(summary,batch.sample.optString("name",Batch.id(batch.sample)),14);
            }
        }
        label(summary,batch.review.toString()+batch.newMods+" new mods, "+added+" new forts, "+matches+" matching forts, "+batch.skipped+
                " invalid or repeated files.\n\n"+incoming.conflicts.size()+" active ID conflicts after adding. Existing switches are preserved. Replacement updates matching forts and metadata.",14);
        AlertDialog.Builder review=new AlertDialog.Builder(this).setTitle("Review import").setView(scrollBox)
            .setNegativeButton("Cancel",null);
        if(added>0)review.setPositiveButton("Add new",(d,w)->attempt(()->{incoming.save(this);open(null);}));
        if(matches>0 || batch.updating)review.setNeutralButton("Add and replace",(d,w)->attempt(()->{
            ModLibrary replaced=ModLibrary.load(this);
            batch.merge(replaced,true);replaced.save(this);open(null);
        }));
        review.show();
    }
    private void done(AlertDialog progress,Action action){
        runOnUiThread(()->{
            if(isDestroyed()||isFinishing())return;
            progress.dismiss();attempt(action);
        });
    }
    protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(result!=RESULT_OK || data==null)return;
        Uri uri=data.getData();
        if(uri!=null && !"content".equals(uri.getScheme())){
            error(new IOException("Choose a document using Android's file picker"));return;
        }
        AlertDialog progress=new AlertDialog.Builder(this).setMessage("Processing library…").setCancelable(false).show();
        new Thread(()->{
            try{
                if(request==EXPORT || request==BACKUP){
                    ModLibrary current=ModLibrary.load(this);
                    try(OutputStream out=getContentResolver().openOutputStream(uri,"wt")){
                        if(out==null)throw new IOException("Cannot write to the selected location");
                        if(request==BACKUP)out.write(current.backup());
                        else ModLibrary.exportZip(current.find(exportKey),out);
                    }
                    done(progress,()->Toast.makeText(this,"Export complete",Toast.LENGTH_LONG).show());
                } else if(request==RESTORE){
                    try(InputStream in=getContentResolver().openInputStream(uri)){
                        ModLibrary restored=ModLibrary.restore(ModLibrary.read(in));
                        done(progress,()->confirm("Replace your library?",
                            "Restore "+restored.mods.size()+" groups with "+restored.winners.size()+" active forts? This replaces all current managed mods and their order.",
                            "Restore",()->{restored.save(this);open(null);}));
                    }
                } else {
                    Batch batch=new Batch(getContentResolver());
                    if(selected!=null)batch.destination=selected;
                    if(request==FOLDER)batch.folder(uri,DocumentsContract.getTreeDocumentId(uri),"/",0);
                    else if(data.getClipData()!=null){
                        for(int i=0;i<data.getClipData().getItemCount();i++)
                            batch.file(data.getClipData().getItemAt(i).getUri());
                    } else batch.file(uri);
                    ModLibrary incoming=ModLibrary.load(this);
                    batch.merge(incoming,false);
                    done(progress,()->review(batch,incoming));
                }
            }catch(Exception e){done(progress,()->error(e));}
        }).start();
    }
}
