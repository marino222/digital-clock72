// Scene, lights, camera and the two switches.
// Units: 1 = 100 mm. Origin of the model: centre of the clock's front.
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { DRACOLoader } from 'three/addons/loaders/DRACOLoader.js';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { Hands, easeInOut, anglesForTime, COLUMNS, ROWS } from './hands.js';

const MOVE_MS = 4000;            // one turn to the next time
const DAY = [7, 19];             // hours that count as day
const LIFT = 0.9;                // exploded on the desk: this much higher
// Exploded view: how far each layer moves, + is towards the front
const LAYERS = {
  enclosure: 1.75, plug: 1.75, displays: 1.15, brackets: 0.65, clips: 0.35,
  ...Object.fromEntries([1, 2, 3, 4, 5, 6, 7, 8].map(n => [`board${n}`, 0])),
  wires: -0.45, ffc: -0.45, master: -0.95, insert: -1.3, cover: -1.6,
};
// Their names: layer, text, where the line starts (on the clock, not exploded)
const LABELS = [
  ['enclosure', 'Enclosure', 0.4, 0.73, -0.08], ['displays', 'Displays', 1.435, 0.6, -0.04], ['brackets', 'Brackets', 1.435, 0.6, -0.03],
  ['clips', 'Clips', 1.55, 0.2, -0.05], ['board8', 'Cluster PCBs', 1.1, 0.63, -0.05], ['ffc', 'Ribbon cables', 0.4, 0.58, -0.08],
  ['master', 'Master PCB', -1.535, 0.63, -0.15], ['wires', 'Power wires', -0.7, 0.05, -0.095], ['cover', 'Back cover', 0.6, 0.718, -0.145],
];
const TILT = THREE.MathUtils.degToRad(-5);   // the feet lean the clock back
const TRAVEL_MS = 2600;          // desk to wall, or exploding, and back
const WALL = { height: 8, far: -22, near: -0.162 };   // clock above the floor; wall behind the clock, at the start and the end
const calm = matchMedia('(prefers-reduced-motion: reduce)').matches;

// For testing: ?time=10:42&place=wall&light=night
const query = new URLSearchParams(location.search);

const LOOKS = {
  day:   { surface: 0xb4b4b2, env: 0.5,  key: 2.4, keyColor: 0xfffaf2, fill: 0.35, glow: 0,    hands: 1.3 },
  night: { surface: 0x4a4d57, env: 0.16, key: 1.1, keyColor: 0x8fa9e0, fill: 0.02, glow: 0.45, hands: 1.6 },
};

const canvas = document.getElementById('scene');
const form = document.getElementById('controls');

function fail(error) {
  console.error(error);
  const image = document.getElementById('fallback');
  image.src = 'model/fallback.jpg';
  image.hidden = false;
  document.getElementById('poster')?.remove();
  canvas.hidden = form.hidden = true;
  document.body.classList.remove('loading', 'night');
}

let renderer;
try { renderer = new THREE.WebGLRenderer({ canvas, antialias: true, preserveDrawingBuffer: query.has('poster') }); } catch (error) { fail(error); }
if (renderer) start().catch(fail);

async function start() {
  renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.VSMShadowMap;
  renderer.shadowMap.autoUpdate = false;   // the hands cast no shadow: only pose() changes it

  const scene = new THREE.Scene();
  scene.background = new THREE.Color();
  const pmrem = new THREE.PMREMGenerator(renderer);
  scene.environment = pmrem.fromScene(new RoomEnvironment(), 0.03).texture;

  const camera = new THREE.PerspectiveCamera(28, 1, 0.1, 200);
  const controls = new OrbitControls(camera, canvas);
  controls.enableDamping = !calm;
  controls.enablePan = false;
  controls.rotateSpeed = 0.7;

  // --- lights
  const key = new THREE.DirectionalLight();
  key.castShadow = true;
  key.shadow.mapSize.set(1024, 1024);
  key.shadow.radius = 6;
  key.shadow.blurSamples = 16;
  key.shadow.bias = -0.0004;
  Object.assign(key.shadow.camera, { left: -3.2, right: 3.2, top: 3.2, bottom: -3.2, near: 1, far: 16 });
  const fill = new THREE.DirectionalLight(0xffffff);
  const glow = new THREE.PointLight(0xfff4e0, 0, 9, 1.2);   // light of the displays at night
  scene.add(key, key.target, fill, glow);

  // --- studio: the floor bends up into the background all the way round, no
  // horizon. Wide enough that the camera always stays inside, also on a phone.
  const paint = new THREE.MeshStandardMaterial({ roughness: 0.85, dithering: true, side: THREE.DoubleSide });
  const FLAT = 22, BEND = 14, profile = [new THREE.Vector2(0, 0)];
  for (let i = 0; i <= 40; i++) {
    const a = i / 40 * Math.PI / 2;
    profile.push(new THREE.Vector2(FLAT + BEND * Math.sin(a), BEND * (1 - Math.cos(a))));
  }
  profile.push(new THREE.Vector2(FLAT + BEND, 60));
  const desk = new THREE.Mesh(new THREE.LatheGeometry(profile, 96), paint);
  const wallPaint = new THREE.MeshStandardMaterial({ roughness: 0.85, dithering: true });
  const wall = new THREE.Mesh(new THREE.PlaneGeometry(240, 240), wallPaint);
  desk.receiveShadow = wall.receiveShadow = true;
  scene.add(desk, wall);

  // --- clock
  const draco = new DRACOLoader().setDecoderPath('vendor/three/draco/');
  const { scene: clock } = await new GLTFLoader().setDRACOLoader(draco).loadAsync('model/clock.glb');
  draco.dispose();
  const part = name => clock.getObjectByName(name);
  clock.traverse(o => {
    if (!o.isMesh) return;
    o.castShadow = o.receiveShadow = true;
  });
  part('enclosure').material.color.setScalar(0.009);
  part('enclosure').material.roughness = 0.75;
  const cover = part('cover');
  cover.material = new THREE.MeshPhysicalMaterial({ color: 0xdfe5e3, roughness: 0.22, transparent: true, opacity: 0.22, depthWrite: false });
  cover.castShadow = false;
  cover.renderOrder = 1;
  const faces = makeFaces();
  part('displays').add(faces.mesh);
  scene.add(clock);

  // The feet decide how high the clock stands
  clock.rotation.x = TILT;
  clock.updateMatrixWorld(true);
  const sole = new THREE.Box3().setFromObject(part('feet'), true).min.y;
  clock.rotation.x = 0;

  const cableMaterial = new THREE.MeshStandardMaterial({ color: 0x1c1c1e, roughness: 0.45 });
  const y0 = -sole;
  // Power cable. It starts inside, where the two feed wires of the master PCB
  // begin, runs along the bottom and leaves through the back cover (desk) or the
  // bottom (wall). Seen from the clock, same number of points: one shape can turn
  // into the other. The desk cable ends under the rising edge of the studio floor.
  const INSIDE = [[-1.2, -0.655, -0.095], [-0.835, -0.66, -0.09], [-0.415, -0.66, -0.09], [-0.155, -0.655, -0.088]];
  const CABLE = {
    desk: [...INSIDE, [0, -0.632, -0.15], [0, -0.632, -0.3], [0.05, 0.08 - y0, -0.66], [0.3, 0.023 - y0, -1.1], [1.6, 0.023 - y0, -2.0], [5, 0.023 - y0, -3.2], [26, 0.023 - y0, -6]],
    wall: [...INSIDE, [-0.02, -0.675, -0.08], [0, -0.78, -0.08], [0, -1.2, -0.13], [0, -2.2, -0.137], [0, -4, -0.137], [0, -8, -0.137], [0, -20, -0.137]],
  };
  const cable = new THREE.Mesh(new THREE.BufferGeometry(), cableMaterial);
  cable.castShadow = cable.receiveShadow = true;
  scene.add(cable);
  function shapeCable(wallness, open, lift, tilt, behind) {
    const X = new THREE.Vector3(1, 0, 0), inner = LAYERS.wires * open, outer = LAYERS.cover * open;
    const place = (p, i, onWall) => {
      const v = new THREE.Vector3(...p);
      v.z += i < 5 || (i === 5 && onWall) ? inner : outer;     // exploded: the inside part moves with the wires
      if (i < 6) return v.applyAxisAngle(X, tilt);             // these points move with the clock,
      if (!onWall) v.y -= lift;                                // the others stay on the desk
      return v;
    };
    const points = CABLE.desk.map((p, i) => place(p, i, false).lerp(place(CABLE.wall[i], i, true), wallness));
    cable.geometry.dispose();
    const curve = new THREE.CatmullRomCurve3(points, false, 'centripetal');
    // Same number of segments between all points: fine where it bends, coarse where it is long and straight
    curve.getPoint = (t, v) => {                               // never goes into the wall
      const p = THREE.CatmullRomCurve3.prototype.getPoint.call(curve, t, v);
      p.z = Math.max(p.z, behind + 0.025);
      return p;
    };
    curve.getPointAt = curve.getPoint;
    curve.getTangentAt = curve.getTangent;
    cable.geometry = new THREE.TubeGeometry(curve, 200, 0.023, 10);
  }

  // The feet fold into the case: they shrink towards a point inside it
  const feet = new THREE.Group(), fold = new THREE.Group(), FOLD = new THREE.Vector3(0, -0.70, -0.08);
  fold.add(part('feet'));
  feet.add(fold);
  scene.add(feet);

  // --- switches
  const { lerp, smoothstep } = THREE.MathUtils;
  const layers = Object.entries(LAYERS).map(([name, offset]) => ({ node: part(name), offset, z: part(name).position.z }));
  const plugY = part('plug').position.y;
  let look = null, fade = null, travel = null, dirty = true;
  const now = { wall: 0, open: 0 };    // where the clock is: 0 = desk / closed, 1 = wall / exploded
  const goal = { wall: 0, open: 0 };   // where it goes

  function pose(wallness, open) {
    now.wall = wallness;
    now.open = open;
    const stand = lerp(y0, WALL.height, wallness);              // height without the exploded view
    const y = stand + LIFT * open * (1 - wallness);             // exploded on the desk: floats above its feet
    const z = -LAYERS.cover * open * wallness;                  // exploded on the wall: the cover stays there
    clock.position.set(0, y, z);
    clock.rotation.x = TILT * (1 - wallness) * (1 - open);
    for (const l of layers) l.node.position.z = l.z + l.offset * open;
    cover.material.opacity = lerp(0.22, 0.42, open);      // easier to see on its own
    part('plug').position.y = plugY - 0.3 * open;
    part('plug').visible = wallness < 0.5;

    const out = 1 - smoothstep(wallness, 0.06, 0.5);
    feet.visible = out > 0;
    feet.position.y = stand;
    feet.rotation.x = TILT * (1 - wallness);
    fold.scale.set(1, Math.max(out, 0.001), Math.max(out, 0.001));
    fold.position.copy(FOLD).multiplyScalar(1 - out).setX(0);

    cable.position.set(0, y, z);

    desk.visible = wallness < 1;
    wall.visible = wallness > 0;
    wall.position.set(0, y, lerp(WALL.far, WALL.near, wallness));
    shapeCable(wallness, open, y - stand, clock.rotation.x, wall.position.z - z);
    wallPaint.opacity = smoothstep(wallness, 0, 0.2);
    const clear = wallPaint.opacity < 1;
    if (wallPaint.transparent !== clear) { wallPaint.transparent = clear; wallPaint.needsUpdate = true; }

    controls.target.set(0, y, z);
    key.position.set(-3.4, y + 5, z + lerp(3.6, 5.2, wallness));
    key.target.position.copy(controls.target);
    const reach = lerp(3.2, 4.6, open);
    Object.assign(key.shadow.camera, { left: -reach, right: reach, top: reach, bottom: -reach });
    key.shadow.camera.updateProjectionMatrix();
    fill.position.set(4, y + 2, z + 3);
    glow.position.set(0, y + 0.7, z + 1.5 + LAYERS.enclosure * open);
    renderer.shadowMap.needsUpdate = true;
    dirty = true;
  }

  function lookFrom(radius, phi, theta) {
    camera.position.setFromSphericalCoords(radius, phi, theta).add(controls.target);
    camera.lookAt(controls.target);
  }

  // Moves the clock to the goal and the camera to a good place for it
  function go(change, start, duration) {
    Object.assign(goal, change);
    // Forget what is left of the last drag, else it turns the clock after the travel
    const eye = camera.position.clone();
    controls.enableDamping = false;
    controls.update();
    controls.enableDamping = !calm;
    camera.position.copy(eye);

    const s = new THREE.Spherical().setFromVector3(eye.sub(controls.target));
    let phi = Math.PI / 2 - (goal.wall ? 0.08 : 0.24), theta = 0.33;
    if (goal.open) {
      phi = Math.PI / 2 - 0.3;
      // On the desk from behind: that is where the components are. On the wall only the front can be seen.
      theta = goal.wall ? 0.9 : (s.theta < 0 ? -1 : 1) * (Math.PI - 0.9);
    }
    travel = { start, duration, from: { ...now }, camera: [s.radius, s.phi, s.theta], to: [phi, theta] };
    controls.enabled = false;
    labels.hide();
  }
  function stepTravel(time) {
    const t = travel.duration > 0 ? Math.min(1, Math.max(0, (time - travel.start) / travel.duration)) : 1;
    const u = easeInOut(t), [radius, phi, theta] = travel.camera;
    pose(lerp(travel.from.wall, goal.wall, u), lerp(travel.from.open, goal.open, u));
    lookFrom(lerp(radius, distance(goal.open), u), lerp(phi, travel.to[0], u), lerp(theta, travel.to[1], u));
    if (t < 1) return;
    controls.minAzimuthAngle = goal.wall ? -1.05 : -Infinity;
    controls.maxAzimuthAngle = goal.wall ? 1.05 : Infinity;
    controls.minPolarAngle = goal.wall ? 0.5 : 0.35;
    controls.maxPolarAngle = goal.wall ? 2.4 : Math.PI / 2 - 0.03;
    controls.enabled = true;
    travel = null;
    if (goal.open) labels.show();
  }

  // --- names of the parts in the exploded view: a line goes up from each part
  // to the start of its name. From right to left: a name that reaches over the
  // line of another one goes one row higher. So no line ever crosses a name.
  const labels = (() => {
    const box = document.getElementById('labels'), v = new THREE.Vector3();
    const items = LABELS.map(([layer, text, ...at]) => {
      const el = document.createElement('div'), name = document.createElement('span');
      name.textContent = text;
      el.append(name);
      box.append(el);
      return { el, name, layer, at, width: 0 };
    });
    return {
      hide() { box.classList.remove('on'); },
      show() {
        for (const i of items) i.width = i.name.offsetWidth;
        box.classList.add('on');
        this.place();
      },
      place() {
        if (!box.classList.contains('on')) return;
        const project = (x, y, z, layer) => {
          clock.localToWorld(v.set(x, y, z + LAYERS[layer] * now.open)).project(camera);
          return [(v.x + 1) / 2 * innerWidth, (1 - v.y) / 2 * innerHeight];
        };
        const seen = items.filter(i => i.layer !== 'wires' || !goal.wall);    // hidden behind the boards
        for (const i of items) i.el.hidden = !seen.includes(i);
        for (const i of seen) [i.x, i.y] = project(...i.at, i.layer);
        // All names above the highest corner of the clock
        let highest = innerHeight;
        for (const layer of ['enclosure', 'cover']) for (const x of [-1.75, 1.75])
          highest = Math.min(highest, project(x, 0.73, -0.16, layer)[1]);
        const done = [];
        for (const i of [...seen].sort((a, b) => b.x - a.x)) {
          i.left = Math.min(i.x, innerWidth - i.width - 8);
          i.row = Math.max(-1, ...done.filter(d => d.x < i.left + i.width + 10).map(d => d.row)) + 1;
          done.push(i);
          const top = Math.max(highest - 14 - i.row * 21, 110);
          i.el.style.transform = `translate(${i.x.toFixed(1)}px, ${top.toFixed(1)}px)`;
          i.el.style.height = `${Math.max(0, i.y - top).toFixed(1)}px`;
          i.name.style.left = `${(i.left - i.x).toFixed(1)}px`;
        }
      },
    };
  })();

  // Far enough that the whole clock fits, also on a phone held upright
  function distance(open) {
    const half = Math.tan(THREE.MathUtils.degToRad(camera.fov / 2));
    return Math.max((open ? 2.9 : 2.0) / (half * camera.aspect), (open ? 2.0 : 1.5) / half);
  }

  const values = name => {
    const l = LOOKS[name];
    return { ...l, surface: new THREE.Color(l.surface), keyColor: new THREE.Color(l.keyColor) };
  };
  function applyLook(l) {
    paint.color.copy(l.surface); wallPaint.color.copy(l.surface); scene.background.copy(l.surface);
    scene.environmentIntensity = l.env;
    key.intensity = l.key; key.color.copy(l.keyColor); fill.intensity = l.fill; glow.intensity = l.glow;
    faces.strength.value = l.hands;
    look = l; dirty = true;
  }
  function setLight(name) {
    document.body.classList.toggle('night', name === 'night');
    if (!look || calm) { applyLook(values(name)); return; }
    fade = { from: look, to: values(name), start: performance.now() };
  }
  function stepFade(now) {
    const t = Math.min(1, (now - fade.start) / 800), l = {};
    for (const k in fade.to) l[k] = fade.to[k].isColor ? fade.from[k].clone().lerp(fade.to[k], t) : THREE.MathUtils.lerp(fade.from[k], fade.to[k], t);
    applyLook(l);
    if (t === 1) fade = null;
  }

  // --- time
  const hands = new Hands();
  let shown = '';
  function showTime(now) {
    if (hands.moving) return;   // finish the movement first
    const d = new Date();
    const [h, m] = query.has('time') ? query.get('time').split(':').map(Number) : [d.getHours(), d.getMinutes()];
    if (`${h}:${m}` === shown) return;
    shown = `${h}:${m}`;
    hands.moveTo(anglesForTime(h, m), now, calm ? 0 : MOVE_MS);
    canvas.setAttribute('aria-label', `3D model of the Kaleidoclock, showing ${String(h).padStart(2, '0')}:${String(m).padStart(2, '0')}`);
  }

  // --- start
  function resize() {
    const w = innerWidth, h = innerHeight, before = distance(goal.open);
    renderer.setSize(w, h, false);
    camera.aspect = w / h;
    camera.updateProjectionMatrix();
    const offset = camera.position.clone().sub(controls.target).multiplyScalar(distance(goal.open) / before);
    camera.position.copy(controls.target).add(offset);
    controls.minDistance = 2;
    controls.maxDistance = Math.min(distance(1) * 1.3, 27);
    dirty = true;
  }
  const hour = new Date().getHours();
  form.place.value = query.get('place') ?? 'desk';
  form.light.value = query.get('light') ?? (hour >= DAY[0] && hour < DAY[1] ? 'day' : 'night');
  camera.aspect = innerWidth / innerHeight;
  go({ wall: +(form.place.value === 'wall'), open: 0 }, 0, 0);
  stepTravel(0);
  setLight(form.light.value);
  resize();
  addEventListener('resize', resize);
  controls.addEventListener('change', () => { dirty = true; });
  form.addEventListener('change', e => {
    if (e.target.name === 'place') go({ wall: +(e.target.value === 'wall') }, performance.now(), calm ? 0 : TRAVEL_MS);
    else setLight(e.target.value);
  });
  const openButton = document.getElementById('open');
  openButton.addEventListener('click', () => {
    go({ open: 1 - goal.open }, performance.now(), calm ? 0 : TRAVEL_MS);
    openButton.textContent = goal.open ? 'Assemble' : 'Explode';
  });
  document.getElementById('turn').addEventListener('click', () => {
    if (!hands.moving) hands.moveTo(hands.to, performance.now(), MOVE_MS, 1);
  });
  faces.set(hands.now);
  renderer.render(scene, camera);
  document.body.classList.remove('loading');      // the scene fades in over the poster
  setTimeout(() => document.getElementById('poster')?.remove(), 1000);
  if (query.has('poster')) return;                // for taking the poster pictures: hands at rest

  // Draws only when something changed: saves battery
  renderer.setAnimationLoop(now => {
    showTime(now);
    if (travel) stepTravel(now); else controls.update();
    if (fade) stepFade(now);
    if (hands.step(now)) { faces.set(hands.now); dirty = true; }
    if (!dirty) return;
    dirty = false;
    renderer.render(scene, camera);
    labels.place();
  });
}

// The lit area of the 24 displays: one glossy disc each, the hands are drawn
// in the shader and stay sharp at every distance.
function makeFaces() {
  const RADIUS = 0.162, PITCH = 0.41, COUNT = COLUMNS * ROWS;
  const geometry = new THREE.CircleGeometry(RADIUS, 64);
  const angles = new THREE.InstancedBufferAttribute(new Float32Array(COUNT * 2), 2);
  angles.setUsage(THREE.DynamicDrawUsage);
  geometry.setAttribute('angles', angles);

  const strength = { value: 1 };
  const material = new THREE.MeshPhysicalMaterial({ color: 0x050506, roughness: 0.1 });
  material.onBeforeCompile = shader => {
    shader.uniforms.strength = strength;
    shader.vertexShader = shader.vertexShader
      .replace('#include <common>', '#include <common>\nattribute vec2 angles; varying vec2 vAngles; varying vec2 vSpot;')
      .replace('#include <begin_vertex>', `#include <begin_vertex>\nvAngles = radians(angles); vSpot = position.xy / ${RADIUS};`);
    // The glow is the light of these displays: it must not mirror in them
    const lights = THREE.ShaderChunk.lights_fragment_begin.replaceAll('NUM_POINT_LIGHTS', '0');
    shader.fragmentShader = shader.fragmentShader
      .replace('#include <lights_fragment_begin>', lights)
      .replace('#include <common>', `#include <common>
        uniform float strength; varying vec2 vAngles; varying vec2 vSpot;
        float hand(float a) {             // distance to a line from the centre to 92 % of the radius
          vec2 d = vec2(sin(a), cos(a));
          return length(vSpot - d * clamp(dot(vSpot, d), 0.0, 0.92)) - 0.068;
        }`)
      .replace('#include <emissivemap_fragment>', `#include <emissivemap_fragment>
        float edge = min(hand(vAngles.x), hand(vAngles.y));
        float soft = max(fwidth(vSpot.x) + fwidth(vSpot.y), 1e-4) * 0.5;
        float lit = 1.0 - smoothstep(-soft, soft, edge);
        totalEmissiveRadiance += strength * mix(vec3(0.0022, 0.0026, 0.0034), vec3(1.0, 0.985, 0.95), lit);`);
  };

  const mesh = new THREE.InstancedMesh(geometry, material, COUNT);
  const place = new THREE.Matrix4();
  for (let i = 0; i < COUNT; i++)
    mesh.setMatrixAt(i, place.makeTranslation((i % COLUMNS - 3.5) * PITCH, (1 - Math.floor(i / COLUMNS)) * PITCH, -0.0047));
  mesh.frustumCulled = false;
  return { mesh, strength, set(dials) { dials.forEach((d, i) => angles.setXY(i, d[0], d[1])); angles.needsUpdate = true; } };
}
