/* <aegis-world> — three.js world view for Aegis (uses vendored three.js r121 + OrbitControls globals).
   Attributes: theme(dark|light), pitch/roll/yaw (deg), depth (m BSL), altitude (m above floor). */
(function () {
  // three.js may be re-evaluated on hot reload, replacing the THREE global and
  // dropping the attached OrbitControls — cache it and re-attach on demand.
  const getOC = () => {
    if (THREE.OrbitControls) { window.__aegisOC = THREE.OrbitControls; return THREE.OrbitControls; }
    if (window.__aegisOC) { THREE.OrbitControls = window.__aegisOC; return window.__aegisOC; }
    return null;
  };
  getOC();
  const THEMES = {
    dark: { bg: 0x0a0b0d, grid: 0x2a4a66, water: 0x58a6ff, floor: 0x23261f, ink: '#9aa0a8', fogFar: 260 },
    light: { bg: 0xe9ebee, grid: 0x8fb3d1, water: 0x2f6fbd, floor: 0xb8ad91, ink: '#5f6470', fogFar: 320 }
  };
  function capsule(r, len, mat) { // rounded cylinder along +x, like the reference model
    const g = new THREE.Group();
    const cyl = new THREE.Mesh(new THREE.CylinderBufferGeometry(r, r, len, 32), mat);
    cyl.rotation.z = Math.PI / 2;
    const s1 = new THREE.Mesh(new THREE.SphereBufferGeometry(r, 24, 24), mat); s1.position.x = len / 2;
    const s2 = new THREE.Mesh(new THREE.SphereBufferGeometry(r, 24, 24), mat); s2.position.x = -len / 2;
    g.add(cyl, s1, s2);
    return g;
  }
  function label(text, color) {
    const c = document.createElement('canvas'); c.width = 160; c.height = 48;
    const x = c.getContext('2d');
    x.font = '600 22px Consolas, monospace'; x.fillStyle = color; x.textBaseline = 'middle';
    x.fillText(text, 6, 24);
    const t = new THREE.CanvasTexture(c); t.minFilter = THREE.LinearFilter;
    const sp = new THREE.Sprite(new THREE.SpriteMaterial({ map: t, transparent: true, depthTest: false }));
    sp.scale.set(5, 1.5, 1);
    return sp;
  }
  function dashed(points, color, opacity) {
    const g = new THREE.BufferGeometry().setFromPoints(points);
    const l = new THREE.Line(g, new THREE.LineDashedMaterial({ color, dashSize: 0.6, gapSize: 0.45, transparent: true, opacity }));
    l.computeLineDistances();
    return l;
  }

  class AegisWorld extends HTMLElement {
    static get observedAttributes() { return ['theme', 'pitch', 'roll', 'yaw', 'depth', 'altitude']; }
    connectedCallback() {
      clearTimeout(this._killT);
      if (!this._init) { this._init = true; this._build(); }
      this._start();
    }
    _start() {
      if (this._running) return;
      if (this._ro) this._ro.disconnect();
      this._ro = new ResizeObserver(() => this._resize());
      this._ro.observe(this);
      this._resize();
      this._running = true;
      const loop = () => {
        if (!this._running) return;
        this._raf = requestAnimationFrame(loop);
        this.controls.update();
        this.renderer.render(this.scene, this.camera);
      };
      loop();
    }
    disconnectedCallback() {
      this._running = false;
      cancelAnimationFrame(this._raf);
      if (this._ro) { this._ro.disconnect(); this._ro = null; }
      // real unmount (not a same-tick DOM move): free the WebGL context so
      // repeated open/close can't exhaust the browser's context limit
      clearTimeout(this._killT);
      this._killT = setTimeout(() => {
        // a DOM move can fire disconnect after reconnect — self-heal if still attached
        if (this.isConnected) { this._start(); return; }
        if (!this.renderer) return;
        if (this.renderer.forceContextLoss) this.renderer.forceContextLoss();
        this.renderer.dispose();
        this.renderer = null;
        while (this.firstChild) this.removeChild(this.firstChild);
        this._init = false;
      }, 0);
    }
    _build() {
      this.style.display = 'block'; this.style.width = '100%'; this.style.height = '100%';
      const depth = parseFloat(this.getAttribute('depth') || '7.6');
      const alt = parseFloat(this.getAttribute('altitude') || '10.4');
      const subY = -depth, floorY = subY - alt;

      this.renderer = new THREE.WebGLRenderer({ antialias: true });
      this.renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
      this.appendChild(this.renderer.domElement);
      this.scene = new THREE.Scene();
      this.camera = new THREE.PerspectiveCamera(55, 1, 0.1, 2000);
      this.camera.position.set(-15, 3, 17);

      // lights
      this.scene.add(new THREE.HemisphereLight(0xbcc7d6, 0x14161a, 0.95));
      const sun = new THREE.DirectionalLight(0xffffff, 0.55); sun.position.set(-30, 40, 20);
      this.scene.add(sun);

      // water surface: translucent sheet + grid
      this.water = new THREE.Mesh(new THREE.PlaneBufferGeometry(240, 240),
        new THREE.MeshBasicMaterial({ transparent: true, opacity: 0.07, side: THREE.DoubleSide, depthWrite: false }));
      this.water.rotation.x = -Math.PI / 2;
      this.scene.add(this.water);
      this.grid = new THREE.GridHelper(240, 24);
      this.grid.material.transparent = true; this.grid.material.opacity = 0.16;
      this.scene.add(this.grid);

      // seafloor with gentle relief
      const fg = new THREE.PlaneGeometry(240, 240, 36, 36);
      fg.rotateX(-Math.PI / 2);
      fg.vertices.forEach(v => { v.y = Math.sin(v.x * 0.11) * Math.cos(v.z * 0.09) * 0.9 + Math.sin(v.x * 0.031 + v.z * 0.045) * 1.4; });
      fg.computeVertexNormals();
      this.floor = new THREE.Mesh(fg, new THREE.MeshLambertMaterial());
      this.floor.position.y = floorY;
      this.scene.add(this.floor);

      // ── vehicle (recreated from the reference uuv-visualization model, 0.05 scale → ~6 m sub)
      const hullMat = new THREE.MeshPhongMaterial({ color: 0x99a3ad, shininess: 60 });
      const darkMat = new THREE.MeshPhongMaterial({ color: 0x5b6570, shininess: 40 });
      const sub = new THREE.Group();
      sub.add(capsule(10, 100, hullMat));                       // hull
      const port = capsule(2, 60, darkMat); port.position.z = -10; sub.add(port);
      const star = capsule(2, 60, darkMat); star.position.z = 10; sub.add(star);
      const prop = new THREE.Mesh(new THREE.CylinderBufferGeometry(5, 5, 2.5, 24), darkMat);
      prop.rotation.z = Math.PI / 2; prop.position.x = -60; sub.add(prop);
      const elev = new THREE.Mesh(new THREE.BoxBufferGeometry(8, 3, 28), hullMat);
      elev.position.x = -45; sub.add(elev);
      const tower = new THREE.Mesh(new THREE.BoxBufferGeometry(15, 15, 10), hullMat);
      tower.position.set(-40, 7.5, 0); sub.add(tower);
      sub.add(new THREE.AxesHelper(70)); // body axes, as in the reference tool
      sub.scale.setScalar(0.05);
      this.sub = new THREE.Group();
      this.sub.add(sub);
      this.sub.position.set(0, subY, 0);
      this.sub.rotation.order = 'YZX'; // reference convention: y=-yaw, z=pitch, x=roll
      this.scene.add(this.sub);

      // breadcrumb (behind) + planned route (ahead)
      const trailPts = new THREE.CatmullRomCurve3([
        new THREE.Vector3(-42, -4.4, 10), new THREE.Vector3(-28, -5.6, 7),
        new THREE.Vector3(-16, -6.6, 3.6), new THREE.Vector3(-7, -7.3, 1.4), new THREE.Vector3(0, subY, 0)
      ]).getPoints(60);
      this.trail = new THREE.Line(new THREE.BufferGeometry().setFromPoints(trailPts),
        new THREE.LineBasicMaterial({ transparent: true, opacity: 0.9 }));
      this.scene.add(this.trail);
      const wps = [new THREE.Vector3(16, -7, -7), new THREE.Vector3(36, -6, -14), new THREE.Vector3(58, -5, -22)];
      this.route = dashed([new THREE.Vector3(0, subY, 0)].concat(wps), 0xffffff, 0.28);
      this.scene.add(this.route);
      this.rings = wps.map((p, i) => {
        const ring = new THREE.Mesh(new THREE.TorusBufferGeometry(1, 0.09, 8, 28),
          new THREE.MeshBasicMaterial({ transparent: true, opacity: i === 0 ? 0.95 : 0.4 }));
        ring.rotation.x = Math.PI / 2; ring.position.copy(p);
        this.scene.add(ring);
        return ring;
      });

      // depth / altitude reference lines + labels
      this.depthLine = dashed([new THREE.Vector3(0, subY + 0.7, 0), new THREE.Vector3(0, 0, 0)], 0x9aa0a8, 0.5);
      this.altLine = dashed([new THREE.Vector3(0, subY - 0.7, 0), new THREE.Vector3(0, floorY + 1.2, 0)], 0x9aa0a8, 0.5);
      this.scene.add(this.depthLine, this.altLine);

      // contact marker at surface
      const contact = new THREE.Mesh(new THREE.OctahedronBufferGeometry(0.9),
        new THREE.MeshBasicMaterial({ color: 0xd9a13f, wireframe: true }));
      contact.position.set(22, 0.4, -20);
      this.scene.add(contact);
      this._contactLabel = label('C-2', '#d9a13f'); this._contactLabel.position.set(22, 2.2, -20);
      this.scene.add(this._contactLabel);

      const OC = getOC();
      this.controls = OC ? new OC(this.camera, this.renderer.domElement) : { update: () => {}, target: new THREE.Vector3(), dispose: () => {} };
      if (OC) {
        this.controls.target.set(0, subY, 0);
        this.controls.enableDamping = true; this.controls.dampingFactor = 0.08;
        this.controls.minDistance = 4; this.controls.maxDistance = 140;
      }

      this._apply();
    }
    attributeChangedCallback() { if (this._init) this._apply(); }
    _resize() {
      if (!this.renderer) return;
      const w = this.clientWidth || 300, h = this.clientHeight || 150;
      this.renderer.setSize(w, h);
      this.camera.aspect = w / h; this.camera.updateProjectionMatrix();
    }
    _apply() {
      const t = THEMES[this.getAttribute('theme') || 'dark'] || THEMES.dark;
      this.scene.background = new THREE.Color(t.bg);
      this.scene.fog = new THREE.Fog(t.bg, 50, t.fogFar);
      this.water.material.color.setHex(t.water);
      this.grid.material.color.setHex(t.grid);
      this.floor.material.color.setHex(t.floor);
      this.trail.material.color.setHex(t.water);
      this.rings.forEach((r, i) => r.material.color.setHex(i === 0 ? t.water : (this.getAttribute('theme') === 'light' ? 0x5f6470 : 0x9aa0a8)));
      const d2r = Math.PI / 180;
      this.sub.rotation.y = -parseFloat(this.getAttribute('yaw') || '0') * d2r;
      this.sub.rotation.z = parseFloat(this.getAttribute('pitch') || '0') * d2r;
      this.sub.rotation.x = parseFloat(this.getAttribute('roll') || '0') * d2r;
      // depth/altitude labels (rebuilt on change)
      if (this._depthLabel) { this.scene.remove(this._depthLabel); this.scene.remove(this._altLabel); }
      const depth = parseFloat(this.getAttribute('depth') || '7.6'), alt = parseFloat(this.getAttribute('altitude') || '10.4');
      this._depthLabel = label(depth.toFixed(1) + ' m', t.ink); this._depthLabel.position.set(0.6, -depth / 2, 0);
      this._altLabel = label(alt.toFixed(1) + ' m', t.ink); this._altLabel.position.set(0.6, -depth - alt / 2, 0);
      this.scene.add(this._depthLabel, this._altLabel);
    }
  }
  if (!customElements.get('aegis-world')) customElements.define('aegis-world', AegisWorld);
})();
