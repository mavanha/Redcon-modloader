/* Shared fort editing controls. Runs after the desktop or mobile startup load. */
(() => {
  const byId = id => document.getElementById(id);
  const mobile = !!window.mobileEditor;
  const header = document.querySelector('.header-actions');
  const css = document.createElement('style');
  css.textContent = `
    .edit-controls,.wall-actions{display:flex;align-items:center;gap:4px;flex-wrap:wrap}
    .wall-actions button{flex:1;padding:5px 7px;font-size:12px}
    .edit-controls button:disabled{opacity:.42;cursor:default}
    .edit-controls{flex-wrap:nowrap}
    .edit-controls button{font-size:18px;min-width:34px;padding:3px 6px}
    .fort-library{box-sizing:border-box;width:min(910px,96vw);height:min(680px,95vh);padding:12px;
      color:#fafafa;background:#17171b;border:1px solid #494950;border-radius:10px;overflow:hidden}
    .fort-library[open]{display:flex;flex-direction:column;gap:10px}
    .fort-library::backdrop{background:#000a}
    .library-head{display:flex;align-items:center;gap:8px}
    .library-head input{flex:1;min-width:0;padding:9px}
    .library-results{overflow:auto;display:grid;grid-template-columns:repeat(auto-fill,minmax(158px,1fr));gap:8px;align-content:start}
    .library-results button{min-height:131px;padding:8px;white-space:normal;text-align:left;overflow-wrap:anywhere}
    .library-results canvas{width:100%;height:68px;display:block;margin-bottom:7px;background:#303846}
    .library-results small{display:block;color:#b5beca;margin-top:3px}
    .wall-actions{padding:4px 0}
    #editFeedback{position:fixed;bottom:15px;left:50%;transform:translateX(-50%);background:#193329;
       color:#d5ffe6;padding:8px 14px;z-index:9000;border-radius:6px;pointer-events:none}
  `;
  document.head.append(css);
  const controls = document.createElement('div');
  controls.className='edit-controls';
  header.insertBefore(controls,byId('btnSaveMod'));
  function button(parent,text,title,action){
    const b=document.createElement('button');
    b.type='button'; b.textContent=text; b.title=title; b.setAttribute('aria-label',title);
    b.onclick=action;parent.append(b);return b;
  }
  let feedbackTimer;
  function notify(message){
    const el=byId('editFeedback')||document.createElement('div');
    el.id='editFeedback';el.setAttribute('role','status');el.textContent=message;
    document.body.append(el);clearTimeout(feedbackTimer);feedbackTimer=setTimeout(()=>el.remove(),2300);
  }

  // Capture editable state directly. The JSON serializer intentionally omits blank fields.
  const fields='fortMode newFortId fortDesc parentFamily iconEmblem iconShade targetFortSelect sceneDonorSelect autoSilhouette replaceSilhouette clearStockTurrets fortName statHp statCrew statAmmo statPower perk0 perk1 perk2 perk3 saveModFolder saveFileName'.split(' ');
  const keys=['cols','rows','grid','rooms','turrets','silhouette','idTouched','fileTouched'];
  function snapshot(){
    const form={};
    for(const id of fields){
      const el=byId(id);
      form[id]=el.type==='checkbox'?el.checked:el.value;
    }
    const model={};
    for(const k of keys)model[k]=state[k];
    return JSON.stringify({form,model});
  }
  function apply(text){
    const {form,model}=JSON.parse(text);
    if(!model || !Array.isArray(model.grid) || !form)throw Error('Invalid draft');
    for(const k of keys)state[k]=model[k];
    for(const id of fields){
      const el=byId(id);
      if(el.type==='checkbox')el.checked=form[id];else el.value=form[id];
    }
    clearSilSelection();
    state.isPainting=false;state.draggingSil=state.draggingTurret=null;
    toggleFortModeUI();renderStage();
  }

  const draftKey='redmod.draft.1.'+(mobile?Library.draftKey():location.pathname);
  const history=[snapshot()];
  let saved=history[0],cursor=0,draftTimer,typingTimer,storageWarning=false;
  const undo=button(controls,'↶','Undo (Ctrl+Z)',()=>step(-1));
  const redo=button(controls,'↷','Redo (Ctrl+Y)',()=>step(1));
  function update(){
    undo.disabled=cursor===0;redo.disabled=cursor===history.length-1;
  }
  function writeDraft(){
    clearTimeout(draftTimer);
    const text=snapshot();
    try{
      if(text===saved)localStorage.removeItem(draftKey);
      else localStorage.setItem(draftKey,text);
    }catch(e){
      if(!storageWarning)notify('Draft storage unavailable. Save a copy manually.');
      storageWarning=true;
    }
  }
  function record(){
    clearTimeout(typingTimer);
    const text=snapshot();
    if(text===history[cursor])return;
    history.splice(cursor+1);history.push(text);
    if(history.length>61)history.shift();
    cursor=history.length-1;update();
    clearTimeout(draftTimer);draftTimer=setTimeout(writeDraft,350);
  }
  function step(delta){
    record();
    if(!history[cursor+delta])return;
    cursor+=delta;apply(history[cursor]);update();writeDraft();
  }
  window.editorHistory={
    snapshot,apply,record,writeDraft,
    saved(text){saved=text||snapshot();writeDraft()},
    discard(){saved=snapshot();writeDraft()}
  };
  update();
  let draft;
  try{draft=localStorage.getItem(draftKey)}catch(e){}
  if(draft && draft!==saved){
    if(confirm('Restore the last unsaved draft? Cancel discards this draft.')){
      try{apply(draft);record();notify('Draft restored')}catch(e){notify('Could not read the draft')}
    }else localStorage.removeItem(draftKey);
  }
  const busy=()=>state.isPainting||state.draggingSil||state.draggingTurret||window.mobileEditor?.gesturing;
  new MutationObserver(()=>{
    if(busy())return;
    clearTimeout(typingTimer);
    typingTimer=setTimeout(record,document.activeElement?.matches('input,textarea')?450:0);
  }).observe(byId('jsonPreview'),{childList:true});
  window.addEventListener('mouseup',()=>{if(!busy())record()});
  document.addEventListener('change',()=>{if(!busy())record()});
  document.addEventListener('focusout',()=>{if(!busy())record()});
  window.addEventListener('pagehide',writeDraft);
  document.addEventListener('visibilitychange',()=>{if(document.hidden)writeDraft()});
  window.addEventListener('keydown',e=>{
    if(e.target.matches('input,textarea,select')||!(e.ctrlKey||e.metaKey))return;
    const k=e.key.toLowerCase();
    if(k==='z'||k==='y'){e.preventDefault();step(k==='y'||e.shiftKey?1:-1)}
    if(k==='d'&&state.mode==='silhouette'&&byId('silDup')){
      e.preventDefault();byId('silDup').click();record();
    }
  });

  function validate(){
    const issues=[];
    if(byId('fortMode').value==='new'?!byId('newFortId').value.trim():!byId('targetFortSelect').value)
      issues.push('Choose a target or enter a fort ID.');
    if(state.rows*state.cols>64 || state.rows>8 || state.cols>32)issues.push('Use at most 64 cells, 32 columns and 8 rows.');
    if(!state.grid.some(row=>row.some(c=>c!=='.')))issues.push('The grid is empty.');
    if(state.turrets.length>8)issues.push('Remove turret mounts above the limit of eight.');
    for(const r of state.rooms){
      if(!canPlaceRoom(r.room,r.x,r.y,r))
        issues.push(r.room+' at '+r.x+','+r.y+' has an unknown ID, overlap or incompatible cell.');
    }
    for(const id of ['statHp','statCrew','statAmmo','statPower']){
      const el=byId(id),n=Number(el.value);
      if(el.validity.badInput || (el.value && (!Number.isInteger(n)||n<0||n>32767)))
        issues.push(el.parentElement.querySelector('label').textContent+' must be a whole number from 0 to 32767.');
    }
    if(state.silhouette.some(p=>!SPRITE_BY_RECT[p.rect]||!p.sx||!p.sy))issues.push('A wall has an unknown sprite or zero scale.');
    return issues;
  }
  function report(issues){return issues.slice(0,7).join('\n')+(issues.length>7?'\n… and '+(issues.length-7)+' more.':'')}
  for(const id of ['btnDownloadJson','btnSaveMod','btnCopyJson']){
    byId(id).addEventListener('click',e=>{
      const issues=validate();
      if(issues.length&&!confirm(report(issues)+'\n\nContinue anyway?')){
        e.preventDefault();e.stopImmediatePropagation();
      }
    },true);
  }
  button(mobile?window.mobileEditor.panel:header,'Check','Check fortress',()=>{
    const issues=validate();if(issues.length)alert(report(issues));else notify('No layout issues found');
  });

  const wallTools=document.createElement('div');wallTools.className='wall-actions';
  byId('silSelectedBox').before(wallTools);
  function transform(op){
    const pieces=[...state.selectedSilIdxs].map(i=>state.silhouette[i]).filter(Boolean);
    if(!pieces.length){notify('Select wall pieces first');return}
    const xs=pieces.map(p=>p.x),ys=pieces.map(p=>p.y);
    const xx=Math.min(...xs)+Math.max(...xs),yy=Math.min(...ys)+Math.max(...ys);
    for(const p of pieces){
      if(op==='flipX'){p.x=xx-p.x;p.sx=-p.sx;p.rot=-(p.rot||0)}
      if(op==='flipY'){p.y=yy-p.y;p.sy=-p.sy;p.rot=-(p.rot||0)}
      if(op==='row')p.y=Math.round(yy/2);
      if(op==='column')p.x=Math.round(xx/2);
    }
    renderStage();record();
  }
  for(const [op,label] of [['flipX','Mirror X'],['flipY','Mirror Y'],['row','Align row'],['column','Align column']])
    button(wallTools,label,label,()=>transform(op));
  button(wallTools,'Select all','Select all wall pieces',()=>{
    state.selectedSilIdxs=new Set(state.silhouette.map((_,i)=>i));
    state.selectedSilIdx=state.silhouette.length-1;renderStage();
  });

  const dialog=document.createElement('dialog');
  dialog.className='fort-library';
  dialog.innerHTML='<div class="library-head"><input type="search" aria-label="Search templates" placeholder="Search by name or ID"><span></span></div><div class="library-results"></div>';
  document.body.append(dialog);
  const head=dialog.firstChild, search=head.firstChild, count=head.lastChild, results=dialog.lastChild;
  button(head,'Close','Close templates',()=>dialog.close());
  function thumbnail(sc,resolution=1){
    const canvas=document.createElement('canvas');
    canvas.width=300*resolution;canvas.height=136*resolution;
    const ctx=canvas.getContext('2d');
    ctx.scale(resolution,resolution);
    if(resolution>1){ctx.fillStyle='#202936';ctx.fillRect(0,0,300,136)}
    const grid=sc.grid||[], cols=sc.gw||grid[0]?.length||1, rows=sc.gh||grid.length||1;
    const scale=Math.min(272/(cols*96),110/(rows*96));
    ctx.translate(150-cols*48*scale,68-rows*48*scale);ctx.scale(scale,scale);
    if(spriteSheetImg.naturalWidth)for(const [id,x,y,a,b,c,d,tx,ty] of sc.sprites||[]){
      const sp=SPRITE_BY_RECT[id];if(!sp)continue;
      ctx.save();ctx.transform(a,c,b,d,tx-sc.ox,ty-sc.oy);
      ctx.drawImage(spriteSheetImg,sp.x,sp.y,sp.w,sp.h,x,y,sp.w,sp.h);ctx.restore();
    }
    const colors={W:'#eb8255',U:'#43bc91',Y:'#f0c252',S:'#8191a4'};
    grid.forEach((row,y)=>[...row].forEach((cell,x)=>{
      if(colors[cell]){ctx.fillStyle=colors[cell];ctx.fillRect(x*96+4,y*96+4,88,88)}
    }));
    return canvas;
  }
  function populate(){
    const query=search.value.toLowerCase().trim();
    results.replaceChildren();results.scrollTop=0;
    const items=Object.entries(SCENES).filter(([id,s])=>(id+' '+(s.name||'')).toLowerCase().includes(query));
    count.textContent=items.length;
    for(const [id,sc] of items){
      const b=button(results,sc.name||id,id,()=>{
        dialog.close();if(loadVanillaFort(id)){clearSilSelection();renderStage();record();window.mobileEditor?.fit()}
      });
      b.prepend(thumbnail(sc));
      const info=document.createElement('small');info.textContent=id+' · '+sc.gw+' × '+sc.gh;b.append(info);
    }
    if(!items.length)results.textContent='No matching fortresses';
  }
  search.oninput=populate;
  spriteSheetImg.addEventListener('load',()=>{if(dialog.open)populate()});
  const browse=button(header,'Templates','Browse vanilla fortresses',()=>{
    if(!Object.keys(SCENES).length){
      alert(mobile?'Launch updated REDMOD once and reopen the editor.':'Launch the game with the loader once and refresh the editor.');return;
    }
    search.value='';populate();dialog.showModal();
    if(mobile)search.blur();else search.focus();
  });
  header.insertBefore(browse,controls);
  function download(blob,name){
    const link=document.createElement('a');
    link.href=URL.createObjectURL(blob);link.download=name;link.click();
    setTimeout(()=>URL.revokeObjectURL(link.href),30000);
  }
  function png(){
    const obj=buildJsonObject();
    const canvas=thumbnail({grid:obj.grid,gw:state.cols,gh:state.rows},4);
    if(mobile)Library.png(canvas.toDataURL('image/png').split(',')[1]);
    else canvas.toBlob(blob=>download(blob,slugify(obj.name||obj.target||obj.id)+'.png'));
  }
  if(mobile)button(window.mobileEditor.panel,'Save grid PNG','Save the current layout as PNG',png);
  else {
    const share=document.createElement('dialog');
    share.className='fort-library';
    share.style.height='min(530px,90vh)';
    share.innerHTML='<div class="library-head"><strong>Share forts</strong></div><div class="library-head"><select aria-label="Saved mod" style="flex:1;min-width:0"></select></div><small>ZIP includes the saved folder. Save edits first. PNG uses the current grid.</small><div class="library-head"><input type="file" accept=".zip,application/zip" aria-label="Open ZIP"><input type="search" placeholder="Find fort in ZIP"></div><div class="library-results"></div>';
    document.body.append(share);
    const [bar,packs,imports]=share.querySelectorAll('.library-head');
    const select=packs.querySelector('select'),[zip,filter]=imports.querySelectorAll('input');
    const cards=share.lastChild;
    button(bar,'Save grid PNG','Save current grid PNG',png);
    button(bar,'Close','Close sharing',()=>share.close());
    const exportBtn=button(packs,'Export ZIP','Export saved mod folder',async()=>{
      try{
        const res=await fetch('/api/pack?mod='+encodeURIComponent(select.value),{method:'POST'});
        if(!res.ok)throw Error((await res.json()).error);
        download(await res.blob(),select.value+'.zip');
      }catch(e){alert(e.message)}
    });
    let packageData;
    function showForts(){
      cards.replaceChildren();
      for(const {group,fort} of packageData.forts){
        const meta=packageData.manifests[group]||{};
        const id=fort.target||fort.id;
        const text=[meta.name,meta.author,meta.version,meta.compatibility,meta.description].filter(Boolean).join(' · ');
        if(!(id+' '+fort.name+' '+text).toLowerCase().includes(filter.value.toLowerCase()))continue;
        const card=button(cards,fort.name||id,'Open '+id,()=>{
          if(!confirm('Load '+id+' into the editor? This replaces the current layout.'))return;
          try{
            loadFromJsonObject(fort);
            byId('saveModFolder').value=slugify(meta.name||'imported');
            byId('saveFileName').value=slugify(id)+'.json';
            record();share.close();
          }catch(e){alert(e.message)}
        });
        if(fort.grid?.length && fort.grid.length<=8 && fort.grid.every(row=>typeof row==='string' && row.length<=32))
          card.prepend(thumbnail({grid:fort.grid}));
        const info=document.createElement('small');info.textContent=id+' · '+text;card.append(info);
      }
      if(!cards.childElementCount)cards.textContent='No matching forts';
    }
    filter.oninput=()=>{if(packageData)showForts()};
    zip.onchange=async()=>{
      const file=zip.files[0];if(!file)return;
      packageData=null;cards.textContent='Reading ZIP…';filter.value='';
      try{
        if(file.size>17*1024*1024)throw Error('ZIP exceeds the import limit');
        const res=await fetch('/api/inspect-zip',{method:'POST',body:file});
        const data=await res.json();if(!res.ok)throw Error(data.error);
        packageData=data;showForts();
      }catch(e){cards.textContent=e.message}
      zip.value='';
    };
    button(header,'Share','Share or open ZIP',async()=>{
      share.showModal();select.replaceChildren();exportBtn.disabled=true;
      try{
        const data=await (await fetch('/api/list')).json();
        const folders=new Set(data.files.map(f=>f.mod));
        for(const folder of folders)select.add(new Option(folder,folder));
        const active=byId('saveModFolder').value;
        if(folders.has(active))select.value=active;
        if(!folders.size)select.add(new Option('Save a mod first',''));
        exportBtn.disabled=!folders.size;
      }catch(e){select.add(new Option('Start the Python editor server to use ZIPs',''))}
    });
  }
})();
