const reducedMotion=window.matchMedia("(prefers-reduced-motion: reduce)").matches;
const finePointer=window.matchMedia("(pointer: fine)").matches;

// Responsive navigation
const menuToggle=document.querySelector(".menu-toggle");
const mobileNav=document.getElementById("mobile-nav");
menuToggle?.addEventListener("click",()=>{
  const open=menuToggle.getAttribute("aria-expanded")==="true";
  menuToggle.setAttribute("aria-expanded",String(!open));
  menuToggle.setAttribute("aria-label",open?"Open navigation":"Close navigation");
  mobileNav.hidden=open;
});
mobileNav?.querySelectorAll("a").forEach(link=>link.addEventListener("click",()=>{
  mobileNav.hidden=true;
  menuToggle?.setAttribute("aria-expanded","false");
  menuToggle?.setAttribute("aria-label","Open navigation");
}));


// Persistent light / dark theme
const themeButtons=[...document.querySelectorAll("[data-theme-toggle]")];
const themeMeta=document.querySelector('meta[name="theme-color"]');
function applyTheme(theme,persist=true){
  const next=theme==="dark"?"dark":"light";
  document.documentElement.dataset.theme=next;
  themeButtons.forEach(button=>{
    const isDark=next==="dark";
    button.setAttribute("aria-pressed",String(isDark));
    button.setAttribute("aria-label",isDark?"Switch to light theme":"Switch to dark theme");
    button.title=isDark?"Switch to light theme":"Switch to dark theme";
    const label=button.querySelector(".theme-label");
    if(label)label.textContent=isDark?"Light mode":"Dark mode";
  });
  if(themeMeta)themeMeta.setAttribute("content",next==="dark"?"#0d141b":"#e8d6b3");
  if(persist){try{localStorage.setItem("sounce-theme",next);}catch(error){/* Storage can be unavailable in private browsing. */}}
  document.dispatchEvent(new CustomEvent("sounce-themechange",{detail:{theme:next}}));
}
themeButtons.forEach(button=>button.addEventListener("click",()=>{
  applyTheme(document.documentElement.dataset.theme==="dark"?"light":"dark");
}));
applyTheme(document.documentElement.dataset.theme||"light",false);

// Scroll reveals
const revealItems=document.querySelectorAll("[data-reveal]");
if(reducedMotion||!("IntersectionObserver" in window))revealItems.forEach(item=>item.classList.add("is-visible"));
else{
  const revealObserver=new IntersectionObserver((entries,observer)=>entries.forEach(entry=>{
    if(entry.isIntersecting){entry.target.classList.add("is-visible");observer.unobserve(entry.target);}
  }),{threshold:.12,rootMargin:"0px 0px -35px 0px"});
  revealItems.forEach(item=>revealObserver.observe(item));
}

// Multi-layer scroll + pointer parallax. The different depth values are intentional.
const parallaxItems=[...document.querySelectorAll("[data-parallax]")];
let pointerTargetX=0,pointerTargetY=0,pointerX=0,pointerY=0,parallaxFrame=0;
if(finePointer&&!reducedMotion){
  window.addEventListener("pointermove",event=>{
    pointerTargetX=(event.clientX/Math.max(1,window.innerWidth)-.5)*2;
    pointerTargetY=(event.clientY/Math.max(1,window.innerHeight)-.5)*2;
  },{passive:true});
  document.documentElement.addEventListener("pointerleave",()=>{pointerTargetX=0;pointerTargetY=0;});
}
function renderParallax(){
  parallaxFrame=0;
  const vh=window.innerHeight||1;
  pointerX+=(pointerTargetX-pointerX)*.09;
  pointerY+=(pointerTargetY-pointerY)*.09;
  for(const item of parallaxItems){
    const rect=item.getBoundingClientRect();
    if(rect.bottom< -220||rect.top>vh+220)continue;
    const depth=Number(item.dataset.parallax||0);
    const center=(rect.top+rect.height*.5-vh*.5)/vh;
    const scrollY=reducedMotion?0:Math.max(-92,Math.min(92,-center*depth*185));
    const mouseX=reducedMotion?0:pointerX*depth*25;
    const mouseY=reducedMotion?0:pointerY*depth*13;
    item.style.setProperty("--parallax-x",mouseX.toFixed(2)+"px");
    item.style.setProperty("--parallax-y",(scrollY+mouseY).toFixed(2)+"px");
  }
}
function queueParallax(){if(!parallaxFrame)parallaxFrame=requestAnimationFrame(renderParallax);}
window.addEventListener("scroll",queueParallax,{passive:true});
window.addEventListener("resize",queueParallax,{passive:true});
if(finePointer&&!reducedMotion)window.addEventListener("pointermove",queueParallax,{passive:true});
queueParallax();

// Subtle 3D tilt on the application windows.
document.querySelectorAll("[data-tilt]").forEach(panel=>{
  if(!finePointer||reducedMotion)return;
  panel.addEventListener("pointermove",event=>{
    const rect=panel.getBoundingClientRect();
    const x=(event.clientX-rect.left)/rect.width-.5;
    const y=(event.clientY-rect.top)/rect.height-.5;
    panel.style.transform="perspective(1400px) rotateX("+(-y*1.7)+"deg) rotateY("+(x*2.2)+"deg)";
  });
  panel.addEventListener("pointerleave",()=>{panel.style.transform="";});
});

// Three-dimensional painterly solar field.
async function initAtlas(){
  const canvas=document.getElementById("atlas-canvas");
  const host=document.getElementById("hero-art");
  if(!canvas||!host)return;
  try{
    const T=await import("https://cdn.jsdelivr.net/npm/three@0.170.0/build/three.module.js");
    const scene=new T.Scene();
    const camera=new T.PerspectiveCamera(36,1,.1,100);
    camera.position.set(0,0,16.5);
    const renderer=new T.WebGLRenderer({canvas,alpha:true,antialias:true,powerPreference:"low-power"});
    renderer.setPixelRatio(Math.min(window.devicePixelRatio||1,1.6));
    renderer.setClearColor(0,0);
    renderer.outputColorSpace=T.SRGBColorSpace;
    renderer.toneMapping=T.ACESFilmicToneMapping;
    renderer.toneMappingExposure=1.22;

    const ambientLight=new T.AmbientLight(0xe6cda0,1.2);scene.add(ambientLight);
    const sunLight=new T.PointLight(0xffc97a,150,28,2);sunLight.position.set(-3,3,4);scene.add(sunLight);
    const redLight=new T.PointLight(0xd42d3c,90,24,2);redLight.position.set(-4,-3,3);scene.add(redLight);
    const tealLight=new T.PointLight(0x477c79,100,26,2);tealLight.position.set(5,2,-1);scene.add(tealLight);

    const root=new T.Group(),radiance=new T.Group(),orbits=new T.Group();
    scene.add(root,radiance,orbits);

    // Deterministic random field for reproducible filaments and pigment flecks.
    let seed=781932;
    const random=()=>{seed=(seed*1664525+1013904223)>>>0;return seed/4294967296;};
    const range=(a,b)=>a+(b-a)*random();

    // Sun and corona.
    const sunGeometry=new T.IcosahedronGeometry(1.13,5);
    const sunPosition=sunGeometry.attributes.position;
    for(let i=0;i<sunPosition.count;i++){
      const v=new T.Vector3().fromBufferAttribute(sunPosition,i);
      const n=1+Math.sin(v.x*7.4+v.y*9.2)*.018+Math.cos(v.z*8.1-v.x*4.3)*.023+Math.sin((v.x+v.y)*15)*.009;
      v.multiplyScalar(n);sunPosition.setXYZ(i,v.x,v.y,v.z);
    }
    sunGeometry.computeVertexNormals();
    const sunMaterial=new T.MeshStandardMaterial({color:0x9e1f2c,roughness:.86,metalness:.08,emissive:0x481019,emissiveIntensity:.54,flatShading:true});
    const sun=new T.Mesh(sunGeometry,sunMaterial);
    sun.position.set(-3.35,2.35,1.25);root.add(sun);
    const corona=new T.Mesh(new T.SphereGeometry(1.31,48,32),new T.MeshBasicMaterial({color:0xf4d9a4,transparent:true,opacity:.54,side:T.BackSide}));
    corona.position.copy(sun.position);root.add(corona);
    const coronaOuter=new T.Mesh(new T.SphereGeometry(1.55,48,32),new T.MeshBasicMaterial({color:0xe7b765,transparent:true,opacity:.12,side:T.BackSide}));
    coronaOuter.position.copy(sun.position);root.add(coronaOuter);
    const redCore=new T.Mesh(new T.SphereGeometry(.97,40,28),new T.MeshBasicMaterial({color:0xb82030,transparent:true,opacity:.42}));
    redCore.position.copy(sun.position);redCore.position.z+=.09;root.add(redCore);

    // Many fine rays, with varied length, brightness and slight curvature.
    const rayPositions=[];
    const rayCount=window.innerWidth<760?190:300;
    for(let i=0;i<rayCount;i++){
      const a=(i/rayCount)*Math.PI*2+range(-.012,.012);
      const inner=range(1.38,1.58),outer=range(2.3,8.7);
      const curve=range(-.2,.2);
      const x0=sun.position.x+Math.cos(a)*inner,y0=sun.position.y+Math.sin(a)*inner;
      const x1=sun.position.x+Math.cos(a+.045)*outer,y1=sun.position.y+Math.sin(a+.045)*outer;
      const mx=(x0+x1)*.5+Math.cos(a+Math.PI/2)*curve,my=(y0+y1)*.5+Math.sin(a+Math.PI/2)*curve;
      rayPositions.push(x0,y0,range(-.7,.8),mx,my,range(-.6,.9),mx,my,range(-.6,.9),x1,y1,range(-.6,1.0));
    }
    const rayGeo=new T.BufferGeometry();rayGeo.setAttribute("position",new T.Float32BufferAttribute(rayPositions,3));
    const rayMaterial=new T.LineBasicMaterial({color:0xffe2a7,transparent:true,opacity:.27});
    radiance.add(new T.LineSegments(rayGeo,rayMaterial));

    // Sweeping painterly currents, in oxidised teal, soot, crimson and mineral gold.
    const strandMats=[
      new T.LineBasicMaterial({color:0x18393b,transparent:true,opacity:.55}),
      new T.LineBasicMaterial({color:0x285b5a,transparent:true,opacity:.48}),
      new T.LineBasicMaterial({color:0x477b75,transparent:true,opacity:.38}),
      new T.LineBasicMaterial({color:0x441b27,transparent:true,opacity:.52}),
      new T.LineBasicMaterial({color:0x9b3b39,transparent:true,opacity:.35}),
      new T.LineBasicMaterial({color:0x8b7351,transparent:true,opacity:.24})
    ];

    const lightStrands=[
      [0x18393b,.55],[0x285b5a,.48],[0x477b75,.38],[0x441b27,.52],[0x9b3b39,.35],[0x8b7351,.24]
    ];
    const darkStrands=[
      [0x8ab9ae,.43],[0x5f948d,.39],[0x9db5a1,.3],[0xa45a68,.34],[0xd17a70,.31],[0xd9b77c,.27]
    ];
    function syncAtlasTheme(){
      const dark=document.documentElement.dataset.theme==="dark";
      const strandPalette=dark?darkStrands:lightStrands;
      strandMats.forEach((material,index)=>{
        material.color.setHex(strandPalette[index][0]);
        material.opacity=strandPalette[index][1];
      });
      rayMaterial.color.setHex(dark?0xf2d6a6:0xffe2a7);
      rayMaterial.opacity=dark?.32:.27;
      ambientLight.color.setHex(dark?0x9bb5ad:0xe6cda0);
      tealLight.color.setHex(dark?0x76b7a6:0x477c79);
      tealLight.intensity=dark?118:100;
      renderer.render(scene,camera);
    }
    document.addEventListener("sounce-themechange",syncAtlasTheme);
    syncAtlasTheme();
    const strandCount=window.innerWidth<760?72:122;
    for(let i=0;i<strandCount;i++){
      const startX=range(-8.8,8.8),startY=range(-4.8,5.2);
      const endX=startX+range(-5.8,5.8),endY=startY+range(-2.1,2.1);
      const bend=range(-2.5,2.5),z=range(-2.3,1.5);
      const curve=new T.CubicBezierCurve3(
        new T.Vector3(startX,startY,z),
        new T.Vector3(startX+range(-2.8,2.8),startY+bend,z+range(-.3,.4)),
        new T.Vector3(endX+range(-2.3,2.3),endY-bend*.65,z+range(-.3,.4)),
        new T.Vector3(endX,endY,z)
      );
      const points=curve.getPoints(42);
      const geometry=new T.BufferGeometry().setFromPoints(points);
      root.add(new T.Line(geometry,strandMats[Math.floor(random()*strandMats.length)]));
    }

    // A small family of fine, engraved orbit paths around each body.
    const orbitSpecs=[
      {x:-3.35,y:2.35,z:.2,r:1.76,rx:1.12,ry:.16,rz:.32},
      {x:-3.35,y:2.35,z:-.1,r:2.02,rx:.82,ry:.7,rz:-.24},
      {x:-4.35,y:-2.65,z:.8,r:.98,rx:1.2,ry:.2,rz:.6}
    ];
    orbitSpecs.forEach((o)=>{
      const ring=new T.Mesh(new T.TorusGeometry(o.r,.008,6,180),new T.MeshBasicMaterial({color:0xf0d39a,transparent:true,opacity:.42}));
      ring.position.set(o.x,o.y,o.z);ring.rotation.set(o.rx,o.ry,o.rz);orbits.add(ring);
    });

    // Tiny suspended flecks behave like dust and fragments of pigment.
    const dustPositions=new Float32Array(960);
    for(let i=0;i<320;i++){dustPositions[i*3]=range(-9,9);dustPositions[i*3+1]=range(-5.6,5.6);dustPositions[i*3+2]=range(-1,3.3);}
    const dustGeometry=new T.BufferGeometry();dustGeometry.setAttribute("position",new T.BufferAttribute(dustPositions,3));
    const dust=new T.Points(dustGeometry,new T.PointsMaterial({color:0xf0d9aa,size:.025,transparent:true,opacity:.57,sizeAttenuation:true}));
    orbits.add(dust);

    let width=0,height=0,frame=0,pageVisible=!document.hidden,heroVisible=false,scrollDepth=0;
    let viewCenterX=0,viewCenterY=0,cameraBaseZ=16.5;
    const resize=()=>{
      const rect=host.getBoundingClientRect(),w=Math.max(1,Math.floor(rect.width)),h=Math.max(1,Math.floor(rect.height));
      if(w===width&&h===height)return;width=w;height=h;
      const aspect=w/h;
      viewCenterX=aspect<.45?-2.5:aspect<.7?-1.8:aspect<1?-.8:0;
      viewCenterY=aspect<.6?.35:0;
      camera.fov=aspect<.76?46:aspect<1?40:36;
      cameraBaseZ=aspect<.76?18.5:aspect<1?17.5:16.5;
      camera.position.set(viewCenterX,viewCenterY,cameraBaseZ);
      renderer.setSize(w,h,false);camera.aspect=aspect;camera.updateProjectionMatrix();
    };
    const resizeObserver=new ResizeObserver(resize);resizeObserver.observe(host);resize();

    const draw=(now)=>{
      frame=0;if(!pageVisible||!heroVisible)return;
      const time=now*.00012;
      pointerX+=(pointerTargetX-pointerX)*.035;
      pointerY+=(pointerTargetY-pointerY)*.035;
      const scrollTarget=Math.min(1,Math.max(0,window.scrollY/Math.max(1,window.innerHeight*1.5)));
      scrollDepth+=(scrollTarget-scrollDepth)*.025;
      const pulse=Math.pow(Math.max(0,Math.sin(time*4.4)),12);
      camera.position.x+=(viewCenterX+pointerX*.34-camera.position.x)*.022;
      camera.position.y+=(viewCenterY-pointerY*.3+scrollDepth*.42-camera.position.y)*.02;
      camera.position.z=cameraBaseZ-scrollDepth*.55;
      camera.lookAt(viewCenterX,viewCenterY-scrollDepth*.2,0);
      root.rotation.y=pointerX*.025+Math.sin(time*.32)*.016;
      root.rotation.x=pointerY*.019+Math.cos(time*.27)*.012;
      root.position.y=Math.sin(time*.54)*.045+scrollDepth*.14;
      radiance.rotation.z=Math.sin(time*.2)*.006+pointerX*.007;
      orbits.rotation.y=-time*.12+pointerX*.018;
      sun.scale.setScalar(1+pulse*.018);
      corona.scale.setScalar(1+pulse*.035);
      sunMaterial.emissiveIntensity=.48+pulse*.22;
      sunLight.intensity=145+pulse*45;
      redLight.intensity=88+pulse*20;
      dust.rotation.z=Math.sin(time*.18)*.012;
      renderer.render(scene,camera);
      if(!reducedMotion)frame=requestAnimationFrame(draw);
    };
    const start=()=>{if(heroVisible&&pageVisible&&!reducedMotion&&!frame)frame=requestAnimationFrame(draw);};
    const stop=()=>{if(frame)cancelAnimationFrame(frame);frame=0;};
    const syncVisibility=()=>{
      if(heroVisible&&pageVisible){if(reducedMotion)renderer.render(scene,camera);else start();}
      else stop();
    };
    const heroObserver=new IntersectionObserver(entries=>{
      heroVisible=entries[0].isIntersecting;
      syncVisibility();
    },{threshold:0.02});
    heroObserver.observe(host);
    document.addEventListener("visibilitychange",()=>{
      pageVisible=!document.hidden;
      syncVisibility();
    });
    host.addEventListener("pointerleave",()=>{pointerTargetX=0;pointerTargetY=0;});
    window.addEventListener("resize",resize,{passive:true});
    if(reducedMotion)renderer.render(scene,camera);else start();
  }catch(error){
    document.documentElement.classList.add("scene-fallback");
    console.warn("Sounce solar field fallback active.",error);
  }
}
initAtlas();
