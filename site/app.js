
const reducedMotion=window.matchMedia("(prefers-reduced-motion: reduce)").matches;
const finePointer=window.matchMedia("(pointer: fine)").matches;

// Navigation
const menuToggle=document.querySelector(".menu-toggle"),mobileNav=document.getElementById("mobile-nav");
menuToggle?.addEventListener("click",()=>{const expanded=menuToggle.getAttribute("aria-expanded")==="true";menuToggle.setAttribute("aria-expanded",String(!expanded));menuToggle.setAttribute("aria-label",expanded?"Open navigation":"Close navigation");mobileNav.hidden=expanded;});
mobileNav?.querySelectorAll("a").forEach(link=>link.addEventListener("click",()=>{mobileNav.hidden=true;menuToggle?.setAttribute("aria-expanded","false");menuToggle?.setAttribute("aria-label","Open navigation");}));

// Reveal individual sections as they enter the viewport.
const revealElements=document.querySelectorAll("[data-reveal]");
if(reducedMotion||!("IntersectionObserver" in window))revealElements.forEach(el=>el.classList.add("is-visible"));
else{const observer=new IntersectionObserver((entries,obs)=>entries.forEach(entry=>{if(entry.isIntersecting){entry.target.classList.add("is-visible");obs.unobserve(entry.target);}}),{threshold:.1,rootMargin:"0px 0px -35px 0px"});revealElements.forEach(el=>observer.observe(el));}

// Multi-plane parallax. Each layer has its own depth coefficient.
const parallaxNodes=[...document.querySelectorAll("[data-parallax]")],tiltNodes=[...document.querySelectorAll("[data-tilt]")];
let px=0,py=0,tx=0,ty=0,parallaxFrame=0;
if(finePointer&&!reducedMotion){
  window.addEventListener("pointermove",e=>{tx=(e.clientX/Math.max(1,innerWidth)-.5)*2;ty=(e.clientY/Math.max(1,innerHeight)-.5)*2;},{passive:true});
  document.documentElement.addEventListener("pointerleave",()=>{tx=0;ty=0;});
}
function updateParallax(){
  parallaxFrame=0;const vh=innerHeight||1;px+=(tx-px)*.08;py+=(ty-py)*.08;
  parallaxNodes.forEach(node=>{
    const r=node.getBoundingClientRect();if(r.bottom< -240||r.top>vh+240)return;
    const depth=Number(node.dataset.parallax||0),center=(r.top+r.height*.5-vh*.5)/vh;
    node.style.setProperty("--parallax-x",(reducedMotion?0:px*depth*19).toFixed(2)+"px");
    node.style.setProperty("--parallax-y",(reducedMotion?0:Math.max(-65,Math.min(65,-center*depth*145))).toFixed(2)+"px");
  });
}
function queueParallax(){if(!parallaxFrame)parallaxFrame=requestAnimationFrame(updateParallax);}
window.addEventListener("scroll",queueParallax,{passive:true});
window.addEventListener("resize",queueParallax,{passive:true});
if(finePointer&&!reducedMotion)window.addEventListener("pointermove",queueParallax,{passive:true});
queueParallax();
tiltNodes.forEach(frame=>{
  if(!finePointer||reducedMotion)return;
  frame.addEventListener("pointermove",e=>{
    const r=frame.getBoundingClientRect(),x=(e.clientX-r.left)/r.width-.5,y=(e.clientY-r.top)/r.height-.5;
    frame.style.transform="perspective(1100px) rotateX("+(-y*2.3)+"deg) rotateY("+(x*2.8)+"deg)";
  });
  frame.addEventListener("pointerleave",()=>{frame.style.transform="";});
});

// Real application screenshots and feature descriptions.
const featureContent={
  arrange:{image:"Sounce-0.png",alt:"Sounce multitrack arrangement with mixer and channel routing",kicker:"THE ARRANGEMENT",title:"See the whole<br><em>picture.</em>",description:"Build a track from clips, layers and movement. Trim, slip, fade, loop and reshape the arrangement without losing sight of the mix.",tags:["CLIP EDITING","MULTITRACK","ROUTING"],label:"ARRANGEMENT + MIXER",caption:"A session in motion."},
  sequence:{image:"Sounce-2.png",alt:"Sounce MIDI step sequencer with a five-row pattern grid",kicker:"THE SEQUENCER",title:"Find the<br><em>rhythm.</em>",description:"Write patterns one hit at a time, or move into the piano roll for pitched ideas. Shape velocity, swing and timing as the pattern takes form.",tags:["STEP EDITOR","PIANO ROLL","MIDI"],label:"STEP SEQUENCER",caption:"Small steps. Full patterns."},
  heat:{image:"Sounce-6.png",alt:"Sounce Heat panel with drive, color, output and mix controls",kicker:"THE HEAT PANEL",title:"Give it a<br><em>character.</em>",description:"Add color with ten drive circuits. Move from subtle saturation to rougher textures, then keep shaping the sound through the insert chain.",tags:["10 DRIVE CIRCUITS","SIX FX SLOTS","SOUND DESIGN"],label:"HEAT / DRIVE",caption:"Shape the tone, not the workflow."},
  flow:{image:"Sounce-7.png",alt:"Sounce Flow guided production panel",kicker:"THE GUIDED WORKFLOW",title:"Start with<br><em>a spark.</em>",description:"Choose a starting point for beats, vocals, lo-fi, electronic, ambient or mixing. Flow gives you a direction without locking you into it.",tags:["GUIDED STARTS","15 TEMPLATES","ONE SESSION"],label:"FLOW / START HERE",caption:"A starting point, never a dead end."}
};
const featureButtons=[...document.querySelectorAll(".feature-tab")],featureImage=document.getElementById("feature-image"),featurePanel=document.getElementById("feature-panel");
function selectFeature(key,focus=false){
  const data=featureContent[key];if(!data||!featureImage)return;
  featureButtons.forEach(b=>{const active=b.dataset.feature===key;b.classList.toggle("is-active",active);b.setAttribute("aria-selected",String(active));b.tabIndex=active?0:-1;if(active&&focus)b.focus();});
  const activeButton=featureButtons.find(b=>b.dataset.feature===key);featurePanel?.setAttribute("aria-labelledby",activeButton?.id||"");
  featureImage.classList.add("is-changing");
  window.setTimeout(()=>{featureImage.src=data.image;featureImage.alt=data.alt;featureImage.onload=()=>featureImage.classList.remove("is-changing");if(featureImage.complete)featureImage.classList.remove("is-changing");},120);
  document.getElementById("feature-kicker").textContent=data.kicker;document.getElementById("feature-title").innerHTML=data.title;document.getElementById("feature-description").textContent=data.description;document.getElementById("image-view-label").textContent=data.label;document.getElementById("image-caption").textContent=data.caption;
  document.getElementById("feature-current").textContent=String(featureButtons.findIndex(b=>b.dataset.feature===key)+1).padStart(2,"0");
  const tags=document.getElementById("feature-tags");tags.replaceChildren(...data.tags.map(tag=>{const span=document.createElement("span");span.textContent=tag;return span;}));
}
featureButtons.forEach((button,index)=>{
  button.addEventListener("click",()=>selectFeature(button.dataset.feature));
  button.addEventListener("keydown",e=>{
    if(!["ArrowDown","ArrowUp","Home","End"].includes(e.key))return;e.preventDefault();let n=index;
    if(e.key==="ArrowDown")n=(index+1)%featureButtons.length;
    if(e.key==="ArrowUp")n=(index-1+featureButtons.length)%featureButtons.length;
    if(e.key==="Home")n=0;if(e.key==="End")n=featureButtons.length-1;
    selectFeature(featureButtons[n].dataset.feature,true);
  });
});

// Interactive signal path.
const workflow={
  capture:{index:"01 / 04",text:"Capture a voice, a room or a loose fragment directly into the session. Count-in and punch controls keep the take inside the arrangement.",detail:"AUDIO INPUT · COUNT-IN · PUNCH",progress:.25},
  arrange:{index:"02 / 04",text:"Move clips through time. Trim their edges, slip the source, draw fades, set loop bounds and gather important moments into named regions.",detail:"CLIPS · FADES · MARKERS · REGIONS",progress:.5},
  process:{index:"03 / 04",text:"Let instruments and effects become part of the composition. Route channels, send a sidechain, and draw automation where the sound needs to move.",detail:"INSTRUMENTS · FX · ROUTING · AUTOMATION",progress:.75},
  export:{index:"04 / 04",text:"Render the whole mix or take only the parts you need. Export WAV or FLAC, stems, a loop or named regions.",detail:"WAV · FLAC · STEMS · REGIONS",progress:1}
};
const signalButtons=[...document.querySelectorAll(".signal-node")],signalLine=document.querySelector(".signal-path-line span");
signalButtons.forEach(button=>button.addEventListener("click",()=>{
  const step=workflow[button.dataset.step];if(!step)return;
  signalButtons.forEach(b=>{const active=b===button;b.classList.toggle("is-selected",active);b.setAttribute("aria-pressed",String(active));});
  document.getElementById("workflow-description").textContent=step.text;
  document.getElementById("workflow-detail").textContent=step.detail;
  if(signalLine)signalLine.style.transform="scaleX("+step.progress+")";
}));

// A 3D sound atlas made from floating pigment bands and tangled teal filaments.
async function initSoundAtlas(){
  const canvas=document.getElementById("sound-canvas"),host=document.getElementById("visual-stage");
  if(!canvas||!host)return;
  try{
    const T=await import("https://cdn.jsdelivr.net/npm/three@0.170.0/build/three.module.js");
    const scene=new T.Scene();scene.fog=new T.FogExp2(0x061317,.018);
    const camera=new T.PerspectiveCamera(34,1,.1,100);camera.position.set(0,0,17.2);
    const renderer=new T.WebGLRenderer({canvas,alpha:true,antialias:true,powerPreference:"low-power"});
    renderer.setPixelRatio(Math.min(devicePixelRatio||1,1.55));renderer.setClearColor(0,0);renderer.outputColorSpace=T.SRGBColorSpace;renderer.toneMapping=T.ACESFilmicToneMapping;renderer.toneMappingExposure=1.12;
    scene.add(new T.AmbientLight(0x95b6a9,1.45));
    const teal=new T.PointLight(0x1c8b91,100,30,2);teal.position.set(-5,3,5);scene.add(teal);
    const amber=new T.PointLight(0xff9951,86,25,2);amber.position.set(4,-2,4);scene.add(amber);
    const bone=new T.PointLight(0xe9d9ae,35,20,2);bone.position.set(-1,6,1);scene.add(bone);
    let seed=923741;
    const rand=()=>{seed=(seed*1664525+1013904223)>>>0;return seed/4294967296;};
    const range=(a,b)=>a+(b-a)*rand();
    const roots=new T.Group(),bandsGroup=new T.Group(),orbits=new T.Group();scene.add(roots,bandsGroup,orbits);
    const palette=[[0x0d5961,4.5,.77,-1.8,-.025],[0xe5d7b4,3.28,.72,.5,.018],[0x061216,2.18,.73,-.6,-.012],[0xe58d35,1.07,.66,1,.012],[0xb2d3c0,-.03,.78,-1.1,-.018],[0xe8d5ad,-1.2,.7,.8,.014],[0xd18a8b,-2.34,.72,-.3,-.014],[0xe96845,-3.46,.78,.9,.017],[0x0b4652,-4.62,.72,-1.4,-.01]];
    const bands=palette.map(([color,y,height,z,tilt],index)=>{
      const geometry=new T.PlaneGeometry(24,height,96,7),pos=geometry.attributes.position;
      for(let i=0;i<pos.count;i++){
        const x=pos.getX(i),py=pos.getY(i);
        pos.setZ(i,Math.sin(x*.55+index*1.13)*.045+Math.sin(x*.18-index)*.07+Math.cos(py*5+x*.32)*.025);
        pos.setY(i,py+Math.sin(x*.25+index)*tilt*x);
      }
      pos.needsUpdate=true;geometry.computeVertexNormals();
      const material=new T.MeshStandardMaterial({color,roughness:.88,metalness:(color===0xe58d35||color===0xe96845)?.16:.04,side:T.DoubleSide});
      const mesh=new T.Mesh(geometry,material);mesh.position.set(range(-.25,.25),y,z);mesh.rotation.z=tilt*.35;bandsGroup.add(mesh);
      return{mesh,y,z,index};
    });
    const rootMats=[
      new T.LineBasicMaterial({color:0x061114,transparent:true,opacity:.84}),
      new T.LineBasicMaterial({color:0x0d353b,transparent:true,opacity:.82}),
      new T.LineBasicMaterial({color:0x14747a,transparent:true,opacity:.58}),
      new T.LineBasicMaterial({color:0x277e7c,transparent:true,opacity:.46}),
      new T.LineBasicMaterial({color:0x23505a,transparent:true,opacity:.67})
    ];
    for(let i=0;i<185;i++){
      const ys=range(-5.3,5.3),ye=ys+range(-2.3,2.3),sx=range(-13,-6),ex=range(6,13),bend=range(-2.9,2.9),z=range(-2.6,2.4);
      const curve=new T.CubicBezierCurve3(new T.Vector3(sx,ys,z),new T.Vector3(range(-6,-1),ys+bend,z+range(-.5,.5)),new T.Vector3(range(1,6),ye-bend*.55,z+range(-.5,.5)),new T.Vector3(ex,ye,z));
      roots.add(new T.Line(new T.BufferGeometry().setFromPoints(curve.getPoints(62)),rootMats[Math.floor(rand()*rootMats.length)]));
      if(i%2===0){
        const p=curve.getPoint(range(.28,.78)),d=range(-1,1);
        const branch=new T.CubicBezierCurve3(p,new T.Vector3(p.x+range(-1.1,1.1),p.y+d*.36,z+.05),new T.Vector3(p.x+range(-1.8,1.8),p.y+d*range(.6,1.4),z+.08),new T.Vector3(p.x+range(-2.4,2.4),p.y+d*range(1.1,2.1),z+.1));
        roots.add(new T.Line(new T.BufferGeometry().setFromPoints(branch.getPoints(30)),rootMats[Math.floor(rand()*rootMats.length)]));
      }
    }
    const fleckPositions=new Float32Array(780);
    for(let i=0;i<260;i++){fleckPositions[i*3]=range(-11,11);fleckPositions[i*3+1]=range(-5.3,5.3);fleckPositions[i*3+2]=range(1.3,3.6);}
    const fleckGeometry=new T.BufferGeometry();fleckGeometry.setAttribute("position",new T.BufferAttribute(fleckPositions,3));
    const flecks=new T.Points(fleckGeometry,new T.PointsMaterial({color:0xb1d4c0,size:.027,transparent:true,opacity:.55,sizeAttenuation:true}));orbits.add(flecks);
    const moonSpecs=[[-4.7,1.02,2.6,.29,0xf2ac48],[2.4,-1.35,2.2,.2,0x238a98],[5.1,-3.18,2.7,.36,0xe9744b],[-2.2,-4.12,2.5,.16,0xb7d8c3],[6.2,2.9,2.1,.13,0xe6d6b5],[-6.8,-2.55,2.3,.12,0xd77b7a]];
    const moons=moonSpecs.map(([x,y,z,r,color],i)=>{
      const mesh=new T.Mesh(new T.SphereGeometry(r,32,24),new T.MeshStandardMaterial({color,roughness:.68,metalness:.12,emissive:color,emissiveIntensity:.12}));
      mesh.position.set(x,y,z);mesh.userData.phase=i*1.7;orbits.add(mesh);
      const halo=new T.Mesh(new T.TorusGeometry(r*1.42,.008,5,72),new T.MeshBasicMaterial({color,transparent:true,opacity:.55}));
      halo.position.copy(mesh.position);halo.rotation.set(.7+i*.18,.2,i*.5);orbits.add(halo);return mesh;
    });
    let w=0,h=0,frame=0,visible=!document.hidden,scroll=0;
    const resize=()=>{const r=host.getBoundingClientRect(),nw=Math.max(1,Math.floor(r.width)),nh=Math.max(1,Math.floor(r.height));if(nw===w&&nh===h)return;w=nw;h=nh;renderer.setSize(w,h,false);camera.aspect=w/h;camera.updateProjectionMatrix();};
    const sizeObserver=new ResizeObserver(resize);sizeObserver.observe(host);resize();
    const draw=now=>{
      frame=0;if(!visible)return;const time=now*.00016;
      px+=(tx-px)*.035;py+=(ty-py)*.035;
      const next=Math.min(1,Math.max(0,window.scrollY/Math.max(1,innerHeight*1.2)));scroll+=(next-scroll)*.035;
      const thump=Math.pow(Math.max(0,Math.sin(time*5.3)),12);
      camera.position.x+=(px*.52-camera.position.x)*.025;
      camera.position.y+=(-py*.25+scroll*.55-camera.position.y)*.018;
      camera.position.z=17.2-scroll*.8;camera.lookAt(0,scroll*-.22,0);
      roots.rotation.y=Math.sin(time*.5)*.025+px*.018;roots.rotation.x=Math.cos(time*.4)*.016+py*.012;
      roots.position.x=px*-.12;roots.position.y=Math.sin(time*.75)*.035+scroll*.18;
      roots.scale.setScalar(1+thump*.012);bandsGroup.rotation.y=px*.012;
      bands.forEach((b,i)=>{const d=i%3-1;b.mesh.position.x=Math.sin(time+i*.77)*.075+px*d*.16;b.mesh.position.y=b.y+Math.sin(time*.65+i*.6)*.045+scroll*(i-4)*.045;b.mesh.position.z=b.z+py*d*.08;b.mesh.scale.y=1+thump*.055;});
      orbits.rotation.y=-time*.12+px*.025;flecks.rotation.z=Math.sin(time*.65)*.018;
      moons.forEach(m=>{m.position.y+=Math.sin(time*1.3+m.userData.phase)*.0008;m.rotation.y+=.0012;});
      teal.intensity=92+Math.sin(time*4.2)*8+thump*26;amber.intensity=78+Math.max(0,Math.sin(time*2.25))*16+thump*25;
      renderer.render(scene,camera);if(!reducedMotion)frame=requestAnimationFrame(draw);
    };
    const start=()=>{if(visible&&!reducedMotion&&!frame)frame=requestAnimationFrame(draw);};
    const stop=()=>{visible=false;if(frame)cancelAnimationFrame(frame);frame=0;};
    document.addEventListener("visibilitychange",()=>{visible=!document.hidden;if(visible&&reducedMotion)renderer.render(scene,camera);else if(visible)start();else stop();});
    host.addEventListener("pointerleave",()=>{tx=0;ty=0;});
    window.addEventListener("resize",resize,{passive:true});
    if(reducedMotion)renderer.render(scene,camera);else start();
  }catch(error){document.documentElement.classList.add("scene-fallback");console.warn("Layered sound artwork fallback active.",error);}
}
initSoundAtlas();
