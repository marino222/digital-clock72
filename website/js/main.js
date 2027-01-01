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
const TILT = THREE.MathUtils.degToRad(-5);   // the feet lean the clock back
const TRAVEL_MS = 2600;          // from the desk to the wall or back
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
  canvas.hidden = form.hidden = true;
  document.body.classList.remove('loading', 'night');
}

let renderer;
try { renderer = new THREE.WebGLRenderer({ canvas, antialias: true }); } catch (error) { fail(error); }
if (renderer) start().catch(fail);

async function start() {
  renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.VSMShadowMap;
  renderer.shadowMap.autoUpdate = false;   // the hands cast no shadow: only setPlace() changes it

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
  // Both seen from the clock, same number of points: one shape can turn into the other
  const CABLE = {
    desk: [[0, -0.64, -0.10], [0, -0.66, -0.3], [0.05, 0.08 - y0, -0.62], [0.3, 0.023 - y0, -1.1], [1.6, 0.023 - y0, -2.0], [5, 0.023 - y0, -3.2], [14, 0.023 - y0, -4.5]],
    wall: [[0, -0.70, -0.08], [0, -0.85, -0.085], [0, -1.2, -0.13], [0, -2.2, -0.137], [0, -4, -0.137], [0, -8, -0.137], [0, -20, -0.137]],
  };
  const cable = new THREE.Mesh(new THREE.BufferGeometry(), cableMaterial);
  cable.castShadow = cable.receiveShadow = true;
  scene.add(cable);
  function shapeCable(k) {
    const points = CABLE.desk.map((p, i) => new THREE.Vector3(...p).lerp(new THREE.Vector3(...CABLE.wall[i]), k));
    cable.geometry.dispose();
    cable.geometry = new THREE.TubeGeometry(new THREE.CatmullRomCurve3(points), 90, 0.023, 10);
  }

  // The feet fold into the case: they shrink towards a point inside it
  const feet = new THREE.Group(), FOLD = new THREE.Vector3(0, -0.70, -0.08);
  clock.add(feet);
  feet.attach(part('feet'));

  // --- switches
  const { lerp, smoothstep } = THREE.MathUtils;
  let look = null, fade = null, travel = null, dirty = true;
  let onWall = 0;    // 0 = on the desk, 1 = on the wall, between = on the way

  function pose(k) {
    onWall = k;
    const y = lerp(y0, WALL.height, k);
    clock.position.y = cable.position.y = y;
    clock.rotation.x = TILT * (1 - k);
    const out = 1 - smoothstep(k, 0.06, 0.5);
    feet.visible = out > 0;
    feet.scale.set(1, Math.max(out, 0.001), Math.max(out, 0.001));
    feet.position.copy(FOLD).multiplyScalar(1 - out).setX(0);
    part('plug').visible = k < 0.5;
    shapeCable(k);

    desk.visible = k < 1;
    wall.visible = k > 0;
    wall.position.set(0, y, lerp(WALL.far, WALL.near, k));
    wallPaint.opacity = smoothstep(k, 0, 0.2);
    const clear = wallPaint.opacity < 1;
    if (wallPaint.transparent !== clear) { wallPaint.transparent = clear; wallPaint.needsUpdate = true; }

    controls.target.set(0, y, 0);
    key.position.set(-3.4, y + 5, lerp(3.6, 5.2, k));
    key.target.position.copy(controls.target);
    fill.position.set(4, y + 2, 3);
    glow.position.set(0, y + 0.7, 1.5);
    renderer.shadowMap.needsUpdate = true;
    dirty = true;
  }

  // Where the camera looks from, seen from the clock
  const START = { desk: [Math.PI / 2 - 0.24, 0.33], wall: [Math.PI / 2 - 0.08, 0.33] };
  function lookFrom(radius, phi, theta) {
    camera.position.setFromSphericalCoords(radius, phi, theta).add(controls.target);
    camera.lookAt(controls.target);
  }

  function setPlace(name, now = performance.now(), duration = TRAVEL_MS) {
    // Forget what is left of the last drag, else it turns the clock after the travel
    const eye = camera.position.clone();
    controls.enableDamping = false;
    controls.update();
    controls.enableDamping = !calm;
    camera.position.copy(eye);
    const s = new THREE.Spherical().setFromVector3(camera.position.clone().sub(controls.target));
    travel = { name, start: now, duration, from: onWall, to: name === 'wall' ? 1 : 0, camera: [s.radius, s.phi, s.theta] };
    controls.enabled = false;
  }
  function stepTravel(now) {
    const t = travel.duration > 0 ? Math.min(1, Math.max(0, (now - travel.start) / travel.duration)) : 1;
    const u = easeInOut(t), [radius, phi, theta] = travel.camera, [toPhi, toTheta] = START[travel.name];
    pose(lerp(travel.from, travel.to, u));
    lookFrom(lerp(radius, distance(), u), lerp(phi, toPhi, u), lerp(theta, toTheta, u));
    if (t < 1) return;
    const free = travel.name === 'desk';
    controls.minAzimuthAngle = free ? -Infinity : -1.05;
    controls.maxAzimuthAngle = free ? Infinity : 1.05;
    controls.minPolarAngle = free ? 0.35 : 0.5;
    controls.maxPolarAngle = free ? Math.PI / 2 - 0.03 : 2.4;
    controls.enabled = true;
    travel = null;
  }

  // Far enough that the whole clock fits, also on a phone held upright
  function distance() {
    const half = Math.tan(THREE.MathUtils.degToRad(camera.fov / 2));
    return Math.max(2.0 / (half * camera.aspect), 1.5 / half);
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
    const w = innerWidth, h = innerHeight, before = distance();
    renderer.setSize(w, h, false);
    camera.aspect = w / h;
    camera.updateProjectionMatrix();
    const offset = camera.position.clone().sub(controls.target).multiplyScalar(distance() / before);
    camera.position.copy(controls.target).add(offset);
    controls.minDistance = 2;
    controls.maxDistance = Math.min(distance() * 1.5, 30);
    dirty = true;
  }
  const hour = new Date().getHours();
  form.place.value = query.get('place') ?? 'desk';
  form.light.value = query.get('light') ?? (hour >= DAY[0] && hour < DAY[1] ? 'day' : 'night');
  camera.aspect = innerWidth / innerHeight;
  setPlace(form.place.value, 0, 0);
  stepTravel(0);
  setLight(form.light.value);
  resize();
  addEventListener('resize', resize);
  controls.addEventListener('change', () => { dirty = true; });
  form.addEventListener('change', e => {
    if (e.target.name === 'place') setPlace(e.target.value, performance.now(), calm ? 0 : TRAVEL_MS);
    else setLight(e.target.value);
  });
  document.getElementById('turn').addEventListener('click', () => {
    if (!hands.moving) hands.moveTo(hands.to, performance.now(), MOVE_MS, 1);
  });
  document.body.classList.remove('loading');

  // Draws only when something changed: saves battery
  renderer.setAnimationLoop(now => {
    showTime(now);
    if (travel) stepTravel(now); else controls.update();
    if (fade) stepFade(now);
    if (hands.step(now)) { faces.set(hands.now); dirty = true; }
    if (!dirty) return;
    dirty = false;
    renderer.render(scene, camera);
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
