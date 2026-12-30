const reducedMotion = window.matchMedia("(prefers-reduced-motion: reduce)").matches;

const featureContent = {
  arrange: {
    image: "Sounce-0.png",
    alt: "Sounce multitrack arrangement with mixer and channel routing",
    kicker: "THE ARRANGEMENT",
    title: "See the whole<br><em>picture.</em>",
    description: "Build a track from clips, layers and movement. Trim, slip, fade, loop and reshape the arrangement without losing sight of the mix.",
    tags: ["CLIP EDITING", "MULTITRACK", "ROUTING"],
    label: "ARRANGEMENT + MIXER",
    caption: "A session in motion."
  },
  sequence: {
    image: "Sounce-2.png",
    alt: "Sounce step sequencer with a five-row pattern grid",
    kicker: "THE SEQUENCER",
    title: "Find the<br><em>rhythm.</em>",
    description: "Write patterns one hit at a time, or move into the piano roll for pitched ideas. Shape velocity, swing and timing as the pattern takes form.",
    tags: ["STEP EDITOR", "PIANO ROLL", "MIDI"],
    label: "STEP SEQUENCER",
    caption: "Small steps. Full patterns."
  },
  heat: {
    image: "Sounce-6.png",
    alt: "Sounce Heat panel with drive, colour, output and mix controls",
    kicker: "THE HEAT PANEL",
    title: "Give it a<br><em>character.</em>",
    description: "Add colour with ten drive circuits. Move from subtle saturation to rougher textures, then keep shaping the sound through the insert chain.",
    tags: ["10 DRIVE CIRCUITS", "SIX FX SLOTS", "SOUND DESIGN"],
    label: "HEAT / DRIVE",
    caption: "Shape the tone, not the workflow."
  },
  flow: {
    image: "Sounce-7.png",
    alt: "Sounce Flow guided production panel with task suggestions",
    kicker: "THE GUIDED WORKFLOW",
    title: "Start with<br><em>a spark.</em>",
    description: "Choose a starting point for beats, vocals, lo-fi, electronic, ambient or mixing. Flow gives you a direction without locking you into it.",
    tags: ["GUIDED STARTS", "15 TEMPLATES", "ONE SESSION"],
    label: "FLOW / START HERE",
    caption: "A starting point, never a dead end."
  }
};

const featureButtons = Array.from(document.querySelectorAll(".feature-tab"));
const featureImage = document.getElementById("feature-image");
const featurePanel = document.getElementById("feature-panel");

function selectFeature(key, moveFocus = false) {
  const data = featureContent[key];
  if (!data || !featureImage) return;
  featureButtons.forEach((button) => {
    const active = button.dataset.feature === key;
    button.classList.toggle("is-active", active);
    button.setAttribute("aria-selected", String(active));
    button.tabIndex = active ? 0 : -1;
    if (active && moveFocus) button.focus();
  });
  const activeButton = featureButtons.find((button) => button.dataset.feature === key);
  featurePanel?.setAttribute("aria-labelledby", activeButton?.id || "");
  featureImage.classList.add("is-changing");
  window.setTimeout(() => {
    featureImage.src = data.image;
    featureImage.alt = data.alt;
    featureImage.onload = () => featureImage.classList.remove("is-changing");
    if (featureImage.complete) featureImage.classList.remove("is-changing");
  }, 130);
  document.getElementById("feature-kicker").textContent = data.kicker;
  document.getElementById("feature-title").innerHTML = data.title;
  document.getElementById("feature-description").textContent = data.description;
  document.getElementById("image-view-label").textContent = data.label;
  document.getElementById("image-caption").textContent = data.caption;
  document.getElementById("feature-current").textContent = String(featureButtons.findIndex((button) => button.dataset.feature === key) + 1).padStart(2, "0");
  const tags = document.getElementById("feature-tags");
  tags.replaceChildren(...data.tags.map((tag) => {
    const item = document.createElement("span");
    item.textContent = tag;
    return item;
  }));
}

featureButtons.forEach((button, index) => {
  button.addEventListener("click", () => selectFeature(button.dataset.feature));
  button.addEventListener("keydown", (event) => {
    if (event.key !== "ArrowDown" && event.key !== "ArrowUp" && event.key !== "Home" && event.key !== "End") return;
    event.preventDefault();
    let next = index;
    if (event.key === "ArrowDown") next = (index + 1) % featureButtons.length;
    if (event.key === "ArrowUp") next = (index - 1 + featureButtons.length) % featureButtons.length;
    if (event.key === "Home") next = 0;
    if (event.key === "End") next = featureButtons.length - 1;
    selectFeature(featureButtons[next].dataset.feature, true);
  });
});

const workflowSteps = {
  capture: {
    description: "Start with a recording or an instrument. Set your input, count in, and capture a take directly into the session.",
    detail: "RECORD AUDIO · COUNT-IN · PUNCH-IN"
  },
  arrange: {
    description: "Shape the timeline around the idea. Move, trim, slip, fade and loop clips, then keep the session moving with markers and regions.",
    detail: "MULTITRACK · CLIP EDITING · REGIONS"
  },
  process: {
    description: "Build the sound with instruments, internal effects, channel routing and automation. Keep the details close to the arrangement.",
    detail: "SYNTH · SAMPLER · EFFECTS · AUTOMATION"
  },
  export: {
    description: "Render a finished mix, a selected track, stems, a loop or named regions to take the session beyond the studio.",
    detail: "WAV · FLAC · STEMS · REGIONS"
  }
};

document.querySelectorAll(".signal-node").forEach((button) => {
  button.addEventListener("click", () => {
    const key = button.dataset.step;
    const data = workflowSteps[key];
    if (!data) return;
    document.querySelectorAll(".signal-node").forEach((node) => {
      const active = node === button;
      node.classList.toggle("is-selected", active);
      node.setAttribute("aria-pressed", String(active));
    });
    document.getElementById("workflow-description").textContent = data.description;
    document.getElementById("workflow-detail").textContent = data.detail;
  });
});

const menuToggle = document.querySelector(".menu-toggle");
const mobileNav = document.getElementById("mobile-nav");
menuToggle?.addEventListener("click", () => {
  const expanded = menuToggle.getAttribute("aria-expanded") === "true";
  menuToggle.setAttribute("aria-expanded", String(!expanded));
  menuToggle.setAttribute("aria-label", expanded ? "Open navigation" : "Close navigation");
  mobileNav.hidden = expanded;
});
mobileNav?.querySelectorAll("a").forEach((link) => link.addEventListener("click", () => {
  mobileNav.hidden = true;
  menuToggle?.setAttribute("aria-expanded", "false");
  menuToggle?.setAttribute("aria-label", "Open navigation");
}));

const revealElements = document.querySelectorAll("[data-reveal]");
if (reducedMotion || !("IntersectionObserver" in window)) {
  revealElements.forEach((element) => element.classList.add("is-visible"));
} else {
  const revealObserver = new IntersectionObserver((entries, observer) => {
    entries.forEach((entry) => {
      if (entry.isIntersecting) {
        entry.target.classList.add("is-visible");
        observer.unobserve(entry.target);
      }
    });
  }, { threshold: 0.12, rootMargin: "0px 0px -35px 0px" });
  revealElements.forEach((element) => revealObserver.observe(element));
}

const tiltFrame = document.querySelector("[data-tilt]");
if (tiltFrame && !reducedMotion && window.matchMedia("(pointer: fine)").matches) {
  tiltFrame.addEventListener("pointermove", (event) => {
    const rect = tiltFrame.getBoundingClientRect();
    const x = (event.clientX - rect.left) / rect.width - 0.5;
    const y = (event.clientY - rect.top) / rect.height - 0.5;
    tiltFrame.style.transform = "perspective(1100px) rotateX(" + (-y * 2.4) + "deg) rotateY(" + (x * 2.8) + "deg)";
  });
  tiltFrame.addEventListener("pointerleave", () => { tiltFrame.style.transform = ""; });
}

async function initSoundScene() {
  const canvas = document.getElementById("sound-canvas");
  const stage = document.getElementById("visual-stage");
  if (!canvas || !stage) return;

  try {
    const THREE = await import("https://cdn.jsdelivr.net/npm/three@0.170.0/build/three.module.js");
    const scene = new THREE.Scene();
    const camera = new THREE.PerspectiveCamera(34, 1, 0.1, 100);
    camera.position.set(0, 0, 7.6);

    const renderer = new THREE.WebGLRenderer({
      canvas,
      alpha: true,
      antialias: true,
      powerPreference: "low-power"
    });
    renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 1.6));
    renderer.setClearColor(0x000000, 0);
    renderer.outputColorSpace = THREE.SRGBColorSpace;
    renderer.toneMapping = THREE.ACESFilmicToneMapping;
    renderer.toneMappingExposure = 1.2;

    scene.add(new THREE.AmbientLight(0x6b5140, 1.25));
    const keyLight = new THREE.PointLight(0xffae52, 95, 15, 2);
    keyLight.position.set(3.2, 2.4, 3.5);
    scene.add(keyLight);
    const rimLight = new THREE.PointLight(0x8a3e16, 90, 14, 2);
    rimLight.position.set(-3.8, -1.3, -2.5);
    scene.add(rimLight);
    const topLight = new THREE.PointLight(0xffd49c, 22, 10, 2);
    topLight.position.set(-1, 4, 2);
    scene.add(topLight);

    const coreGeometry = new THREE.IcosahedronGeometry(1.24, 6);
    const coreMaterial = new THREE.MeshPhysicalMaterial({
      color: 0x9a551f,
      metalness: 0.72,
      roughness: 0.23,
      clearcoat: 1,
      clearcoatRoughness: 0.16,
      emissive: 0x4a1b06,
      emissiveIntensity: 0.38
    });
    const core = new THREE.Mesh(coreGeometry, coreMaterial);
    scene.add(core);

    const wireGeometry = new THREE.WireframeGeometry(coreGeometry);
    const wireMaterial = new THREE.LineBasicMaterial({ color: 0xffc078, transparent: true, opacity: 0.16 });
    const wire = new THREE.LineSegments(wireGeometry, wireMaterial);
    wire.scale.setScalar(1.002);
    core.add(wire);

    const haloGroup = new THREE.Group();
    scene.add(haloGroup);
    const haloMaterial = new THREE.MeshBasicMaterial({ color: 0xe99a4a, transparent: true, opacity: 0.33 });
    const haloSpecs = [
      { radius: 1.83, tube: 0.008, x: 0.33, y: 0.12, z: 0.16 },
      { radius: 2.13, tube: 0.005, x: 1.18, y: 0.48, z: -0.27 },
      { radius: 1.55, tube: 0.004, x: 1.48, y: -0.58, z: 0.7 }
    ];
    const halos = haloSpecs.map((spec) => {
      const ring = new THREE.Mesh(new THREE.TorusGeometry(spec.radius, spec.tube, 8, 180), haloMaterial.clone());
      ring.rotation.set(spec.x, spec.y, spec.z);
      haloGroup.add(ring);
      return ring;
    });

    const particleCount = 85;
    const particlePositions = new Float32Array(particleCount * 3);
    const particlePhases = [];
    for (let i = 0; i < particleCount; i += 1) {
      const angle = (i / particleCount) * Math.PI * 2;
      const radius = 2.5 + Math.sin(i * 12.989) * 0.18;
      particlePositions[i * 3] = Math.cos(angle) * radius;
      particlePositions[i * 3 + 1] = Math.sin(angle * 1.7) * 1.75;
      particlePositions[i * 3 + 2] = Math.sin(angle) * radius * 0.24;
      particlePhases.push(angle);
    }
    const particleGeometry = new THREE.BufferGeometry();
    particleGeometry.setAttribute("position", new THREE.BufferAttribute(particlePositions, 3));
    const particles = new THREE.Points(
      particleGeometry,
      new THREE.PointsMaterial({ color: 0xffbf78, size: 0.018, transparent: true, opacity: 0.65, sizeAttenuation: true })
    );
    scene.add(particles);

    const pointer = { x: 0, y: 0, targetX: 0, targetY: 0 };
    const pulseState = { manual: 0 };
    let scrollFactor = 0;
    let lastWidth = 0;
    let lastHeight = 0;

    const resize = () => {
      const rect = stage.getBoundingClientRect();
      const width = Math.max(1, Math.floor(rect.width));
      const height = Math.max(1, Math.floor(rect.height));
      if (width === lastWidth && height === lastHeight) return;
      lastWidth = width;
      lastHeight = height;
      renderer.setSize(width, height, false);
      camera.aspect = width / height;
      camera.updateProjectionMatrix();
    };
    const resizeObserver = new ResizeObserver(resize);
    resizeObserver.observe(stage);
    resize();

    stage.addEventListener("pointermove", (event) => {
      if (event.pointerType === "touch") return;
      const rect = stage.getBoundingClientRect();
      pointer.targetX = ((event.clientX - rect.left) / rect.width - 0.5) * 2;
      pointer.targetY = ((event.clientY - rect.top) / rect.height - 0.5) * 2;
    });
    stage.addEventListener("pointerleave", () => {
      pointer.targetX = 0;
      pointer.targetY = 0;
    });

    const pulseButton = document.getElementById("pulse-control");
    const triggerPulse = () => {
      pulseState.manual = 1;
      stage.classList.remove("is-pulsing");
      void stage.offsetWidth;
      stage.classList.add("is-pulsing");
    };
    pulseButton?.addEventListener("click", triggerPulse);
    canvas.addEventListener("click", triggerPulse);

    const start = performance.now();
    let animationFrame = 0;
    const render = (now) => {
      animationFrame = requestAnimationFrame(render);
      const elapsed = (now - start) * 0.001;
      const beatWindow = (elapsed % 1.32) / 1.32;
      const ambientPulse = Math.exp(-beatWindow * 17);
      const pulse = Math.max(ambientPulse * 0.7, pulseState.manual);
      pulseState.manual *= 0.88;

      pointer.x += (pointer.targetX - pointer.x) * 0.035;
      pointer.y += (pointer.targetY - pointer.y) * 0.035;
      const scrollProgress = Math.min(1, Math.max(0, -stage.getBoundingClientRect().top / Math.max(1, window.innerHeight)));
      scrollFactor += (scrollProgress - scrollFactor) * 0.035;

      core.rotation.y = elapsed * 0.16 + pointer.x * 0.2;
      core.rotation.x = Math.sin(elapsed * 0.22) * 0.12 + pointer.y * 0.12;
      core.scale.setScalar(1 + pulse * 0.075);
      wire.rotation.y = -elapsed * 0.08;
      haloGroup.rotation.y = elapsed * 0.075 + pointer.x * 0.12;
      haloGroup.rotation.x = Math.sin(elapsed * 0.18) * 0.12 + pointer.y * 0.1;
      halos[0].scale.setScalar(1 + pulse * 0.055);
      halos[1].rotation.z += 0.0008;
      halos[2].rotation.x -= 0.00055;
      particles.rotation.y = -elapsed * 0.025;
      particles.rotation.x = Math.sin(elapsed * 0.16) * 0.035;
      keyLight.intensity = 95 + pulse * 24;
      camera.position.x += (pointer.x * 0.28 - camera.position.x) * 0.025;
      camera.position.y += ((-pointer.y * 0.2 - scrollFactor * 0.12) - camera.position.y) * 0.025;
      camera.lookAt(0, 0, 0);
      renderer.render(scene, camera);
      if (reducedMotion) {
        cancelAnimationFrame(animationFrame);
        return;
      }
    };

    if (reducedMotion) {
      renderer.render(scene, camera);
    } else {
      animationFrame = requestAnimationFrame(render);
    }

    window.addEventListener("resize", resize, { passive: true });
  } catch (error) {
    document.documentElement.classList.add("scene-fallback");
    console.warn("Sounce visual scene unavailable; using the static visual fallback.", error);
  }
}

initSoundScene();
