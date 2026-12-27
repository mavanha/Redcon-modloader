(() => {
  const q = s => document.querySelector(s);
  const css = document.createElement('style');
  css.textContent = `
    .brand,#btnDownloadJson,#btnCopyJson,#btnImportFile,#saveServerBox,#serverStatus{display:none!important}
    header{padding:3px 8px;min-height:44px;overflow:auto}
    .header-actions{display:flex;flex-wrap:nowrap;gap:6px;width:100%}
    button{min-height:36px;white-space:nowrap;touch-action:manipulation}
    #btnSaveMod{position:sticky;right:0;z-index:2;flex-shrink:0;margin-left:auto;display:block!important}
    .workspace{display:flex;position:relative}
    .canvas-area{min-width:0;width:100%}
    .workspace>aside{position:absolute;top:0;bottom:0;display:none;z-index:5000;box-shadow:0 0 24px #000b}
    .workspace>.sidebar{left:0;width:min(290px,85vw)}
    .workspace>.inspector{right:0;width:min(345px,90vw);overflow:auto}
    .workspace>aside.open{display:flex;flex-direction:column}
    header{height:44px;flex:none;overflow:hidden;padding:3px 6px}
    .header-actions{min-width:0;gap:5px;overflow-x:auto;scrollbar-width:none}
    .header-actions>*{flex:none}
    .header-actions select{height:36px;font-weight:600}
    .header-actions button,.header-actions select{padding:4px 6px;border-radius:6px}
    .header-actions .mode-select{color:#ffbd75;border-color:#945726}
    .header-actions{gap:4px}
    .header-actions .edit-controls{gap:2px}
    .toolbar,.status-bar{display:none!important}
    .workspace>.view-panel{right:0;width:min(330px,90vw);background:#19191d;overflow:auto;padding:12px;gap:12px}
    .view-panel .tool-group{flex:none;flex-wrap:wrap;gap:7px;white-space:nowrap}
    .view-panel button{min-width:36px}
    .view-panel strong{color:#efb16b}
    .sil-palette{grid-auto-rows:86px}
    .sil-card{height:86px}
    .sil-card-name{flex:none;font-size:10px}
    .sil-thumb-wrap{flex:none}
    .workspace.preview .grid-stage{background:transparent;outline:none}
    .workspace.preview .grid-stage .cell,.workspace.preview .placed-room,
    .workspace.preview .turret-pin,.workspace.preview .foundation-line{visibility:hidden!important}
    .workspace.preview .canvas-pad{background-image:none!important;pointer-events:none}
    .workspace.preview .donor-sil-piece{opacity:1}
    .workspace.preview .sil-piece{outline:none!important}
    @media(max-width:640px){.header-actions button,.header-actions select{padding:3px 6px;font-size:12px}}
    .stage-wrap{justify-content:flex-start;align-items:flex-start;padding:8px;min-height:0}
    .canvas-pad{margin:auto;touch-action:none;user-select:none;-webkit-user-select:none}
    .status-bar{white-space:nowrap;overflow-x:auto;flex-shrink:0}
    .brush-btn,.room-card,.sil-card{min-height:38px}
    input,select{min-height:32px}
    .active-mobile{outline:2px solid #f6a64d}
  `;
  document.head.append(css);
  const actions=q('.header-actions');
  function button(label,fn){
    const b=document.createElement('button');
    b.textContent=label; b.onclick=fn;
    actions.insertBefore(b,q('#btnSaveMod')); return b;
  }
  function close(){document.querySelectorAll('aside.open').forEach(el=>el.classList.remove('open'))}
  function show(s){const el=q(s),was=el.classList.contains('open');close();if(!was)el.classList.add('open')}
  const modes=document.createElement('select');
  modes.className='mode-select';
  modes.setAttribute('aria-label','Editing mode');
  for(const b of document.querySelectorAll('.mode-btn')) modes.add(new Option(b.textContent,b.dataset.mode));
  actions.insertBefore(modes,q('#btnSaveMod'));
  const panel=document.createElement('aside');
  panel.className='view-panel';
  q('.workspace').append(panel);
  const title=document.createElement('strong');
  title.textContent='Canvas and grid';
  panel.append(title,...[...document.querySelectorAll('.toolbar .tool-group')].slice(1));
  const fit=document.createElement('button');
  fit.textContent='Fit fortress';
  fit.onclick=()=>{close();fitGrid()};
  panel.append(fit);
  function editMode(){
    q('.workspace').classList.remove('preview');
    preview.classList.remove('active-mobile');
  }
  button('Tools',()=>{editMode();show('.sidebar')});
  button('Properties',()=>show('.inspector'));
  const action=document.createElement('select');
  action.setAttribute('aria-label','Touch action');
  for(const label of ['Edit','Erase','Pan','Multi'])action.add(new Option(label,label));
  action.lastChild.hidden=true;
  actions.insertBefore(action,q('#btnSaveMod'));
  action.onchange=()=>{editMode();close()};
  button('View',()=>show('.view-panel'));
  const preview=button('Preview',()=>{
    close();
    preview.classList.toggle('active-mobile',q('.workspace').classList.toggle('preview'));
  });
  modes.onchange=()=>{
    close();setMode(modes.value);
    action.value='Edit';action.lastChild.hidden=modes.value!=='silhouette';preview.classList.remove('active-mobile');
    q('.workspace').classList.remove('preview');
  };
  q('.sidebar').addEventListener('click',e=>{if(e.target.closest('.brush-btn,.room-card,.sil-card'))close()},true);
  q('.stage-wrap').addEventListener('pointerdown',e=>{
    if(q('aside.open')){close();e.stopPropagation();e.preventDefault()}
  },true);
  const wrap=q('.stage-wrap');
  const pad=q('.canvas-pad');
  let drag;
  function simulate(node,type,e){
    node.dispatchEvent(new MouseEvent(type,{bubbles:true,cancelable:true,clientX:e.clientX,clientY:e.clientY,
      ctrlKey:action.value==='Multi',button:type==='contextmenu'?2:0,buttons:type==='mouseup'?0:1}));
  }
  pad.addEventListener('pointerdown',e=>{
    if(!e.isPrimary || e.pointerType==='mouse')return;
    e.preventDefault(); close();
    const node=e.target;
    if(action.value==='Erase'){
      if(node.closest('.cell') && state.mode==='paint'){
        const old=state.brush;state.brush='.';simulate(node,'mousedown',e);simulate(window,'mouseup',e);state.brush=old;
      } else simulate(node,'contextmenu',e);
      return;
    }
    drag={node,x:e.clientX,y:e.clientY,left:wrap.scrollLeft,top:wrap.scrollTop,pan:action.value==='Pan'};
    if(action.value==='Multi'){
      if(node.closest('.sil-piece'))simulate(node,'mousedown',e);
      drag=null;return;
    }
    if(!drag.pan)simulate(node,'mousedown',e);
  });
  window.addEventListener('pointermove',e=>{
    if(!drag||!e.isPrimary||pinch)return;
    const dx=e.clientX-drag.x,dy=e.clientY-drag.y;
    if(drag.pan){wrap.scrollTo(drag.left-dx,drag.top-dy);return}
    if(Math.hypot(dx,dy)>6)drag.moved=true;
    if(state.isPainting){
      const cell=document.elementFromPoint(e.clientX,e.clientY)?.closest('.cell');
      if(cell)simulate(cell,'mouseenter',e);
    }
    simulate(window,'mousemove',e);
  });
  function end(e){
    if(!drag||!e.isPrimary||pinch)return;
    if(!drag.pan){
      simulate(window,'mouseup',e);
      if(!drag.moved && e.type==='pointerup' && drag.node.isConnected)simulate(drag.node,'click',e);
    }
    drag=null;
  }
  window.addEventListener('pointerup',end);
  window.addEventListener('pointercancel',end);
  pad.addEventListener('click',e=>{if(e.isTrusted && e.pointerType!=='mouse')e.stopImmediatePropagation()},true);
  // Old exporters treated sin(angle) as radians, turning right angles into ~57 degrees.
  const stale=Object.values(SCENES).some(sc=>sc.sprites.some(t=>
    Math.abs(Math.abs(Math.atan2(t[5],t[3]))-1)<1e-7));
  const updateHint='Old wall data detected. Use Create and install REDMOD in the manager, launch REDMOD once and reopen the editor.';
  if(stale)setTimeout(()=>alert(updateHint),300);
  const api=window.mobileEditor={panel,gesturing:false,fit(){close();fitGrid()}};
  const touches=new Map();
  let beforeTouch,pinch;
  function geometry(){
    const [a,b]=[...touches.values()];
    return {x:(a.clientX+b.clientX)/2,y:(a.clientY+b.clientY)/2,
      distance:Math.max(1,Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY))};
  }
  wrap.style.touchAction='none';
  wrap.addEventListener('pointerdown',e=>{
    if(e.pointerType!=='touch')return;
    touches.set(e.pointerId,e);
    wrap.setPointerCapture(e.pointerId);
    if(touches.size===1){
      window.editorHistory?.record();
      beforeTouch=window.editorHistory?.snapshot();
      api.gesturing=true;
    }else if(touches.size===2){
      drag=null;
      if(beforeTouch)window.editorHistory.apply(beforeTouch);
      const g=geometry(),r=pad.getBoundingClientRect();
      pinch={zoom:state.zoom,d:g.distance,x:(g.x-r.left)/CELL_PX,y:(g.y-r.top)/CELL_PX};
    }
  },true);
  window.addEventListener('pointermove',e=>{
    if(!touches.has(e.pointerId))return;
    touches.set(e.pointerId,e);
    if(!pinch||touches.size!==2)return;
    const g=geometry(),z=Math.round(pinch.zoom*g.distance/pinch.d*20)/20;
    if(z!==state.zoom)setZoom(z);
    const r=pad.getBoundingClientRect();
    wrap.scrollBy(r.left+pinch.x*CELL_PX-g.x,r.top+pinch.y*CELL_PX-g.y);
  });
  function release(e){
    if(!touches.delete(e.pointerId)||touches.size)return;
    pinch=null;api.gesturing=false;
    window.editorHistory?.record();
  }
  window.addEventListener('pointerup',release);
  window.addEventListener('pointercancel',release);
  const original=JSON.parse(Library.initial()||'null');
  if(original){
    const target=original.target||original.id;
    const select=q('#targetFortSelect');
    if(!original.new_player_fort && ![...select.options].some(o=>o.value===target))
      select.add(new Option(target,target));
    loadFromJsonObject({...original,target});
  }
  function fitGrid(){
    const available=Math.min((wrap.clientWidth-24)/(state.cols+1),(wrap.clientHeight-12)/(state.rows+1));
    setZoom(Math.max(.35,Math.min(.85,Math.floor(available/68*20)/20)));
    requestAnimationFrame(()=>{
    const grid=q('#gridStage').getBoundingClientRect(), viewport=wrap.getBoundingClientRect();
    wrap.scrollBy(grid.left-viewport.left+(grid.width-viewport.width)/2,
      grid.top-viewport.top+(grid.height-viewport.height)/2);
    });
  }
  fitGrid();
  const baseline=buildJsonObject();
  new MutationObserver(()=>{modes.value=state.mode}).observe(q('.toolbar'),{attributes:true,subtree:true,attributeFilter:['class']});
  q('#btnSaveMod').onclick=()=>{
    const now=buildJsonObject();
    const result=original?{...original}:now;
    if(original && !!original.new_player_fort!==!!now.new_player_fort){
      Library.save(JSON.stringify(now));return;
    }
    if(original){
      for(const key of new Set([...Object.keys(baseline),...Object.keys(now)])){
        if(JSON.stringify(now[key])!==JSON.stringify(baseline[key]))result[key]=now[key];
      }
    }
    Library.save(JSON.stringify(result));
  };
  if(!Library.rects().startsWith('[['))q('#hintText').textContent='No sprite previews. Install REDCON 2.2.0 for artwork.';
})();
