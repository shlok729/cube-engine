import { forwardRef, useEffect, useImperativeHandle, useRef } from 'react';
import * as THREE from 'three';
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js';
import { RoundedBoxGeometry } from 'three/examples/jsm/geometries/RoundedBoxGeometry.js';
import { FACELET_GEOM, moveSpec } from './cubeLogic.js';
import { COLORS, UNKNOWN_COLOR } from './colors.js';

const easeInOut = (t) => (t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2);
const HOME_POSITION = [5.4, 4.6, 6.6];

function roundedRectShape(size, radius) {
  const h = size / 2;
  const s = new THREE.Shape();
  s.moveTo(-h + radius, -h);
  s.lineTo(h - radius, -h);
  s.quadraticCurveTo(h, -h, h, -h + radius);
  s.lineTo(h, h - radius);
  s.quadraticCurveTo(h, h, h - radius, h);
  s.lineTo(-h + radius, h);
  s.quadraticCurveTo(-h, h, -h, h - radius);
  s.lineTo(-h, -h + radius);
  s.quadraticCurveTo(-h, -h, -h + radius, -h);
  return s;
}

/**
 * Vanilla Three.js controller (no React inside).
 *
 * Anti-drift design
 *  - The 26 cubie groups keep a fixed home transform for their entire life; the only thing that is
 *    ever rotated is the temporary pivot group.
 *  - During a turn the 9 layer cubies are re-parented to the pivot, whose rotation is set each frame
 *    from an ABSOLUTE angle (target * ease(elapsed/duration)); there is no `rotation += delta`.
 *  - When the turn ends the pivot quaternion is reset to identity, the cubies go back to the root
 *    (their own transforms were never touched, so they are bit-identical to before), and every
 *    sticker colour is repainted from the logical 54-char facelet string.
 */
export class CubeController {
  constructor(container, getFacelets) {
    this.container = container;
    this.getFacelets = getFacelets;
    this.anim = null;
    this.disposed = false;

    this.renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true, powerPreference: 'high-performance' });
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 1.05;
    this.renderer.domElement.style.display = 'block';
    container.appendChild(this.renderer.domElement);

    this.scene = new THREE.Scene();
    this.camera = new THREE.PerspectiveCamera(36, 1, 0.1, 100);
    this.camera.position.set(...HOME_POSITION);

    // Crisp three-point lighting.
    this.scene.add(new THREE.HemisphereLight(0xdfe8ff, 0x1a1d27, 1.1));
    const key = new THREE.DirectionalLight(0xffffff, 2.2);
    key.position.set(5, 9, 7);
    const fill = new THREE.DirectionalLight(0x9db4ff, 0.7);
    fill.position.set(-7, 3, 4);
    const rim = new THREE.DirectionalLight(0xffffff, 0.8);
    rim.position.set(-3, -6, -8);
    this.scene.add(key, fill, rim);

    this.controls = new OrbitControls(this.camera, this.renderer.domElement);
    this.controls.enablePan = false;
    this.controls.enableDamping = true;
    this.controls.dampingFactor = 0.08;
    this.controls.rotateSpeed = 0.85;
    this.controls.minDistance = 7;
    this.controls.maxDistance = 15;

    this.root = new THREE.Group();
    this.pivot = new THREE.Group();
    this.scene.add(this.root, this.pivot);

    // Shared resources.
    this.materials = {};
    for (const [k, c] of Object.entries(COLORS)) {
      this.materials[k] = new THREE.MeshStandardMaterial({ color: c, roughness: 0.38, metalness: 0.0 });
    }
    this.unknownMat = new THREE.MeshStandardMaterial({ color: UNKNOWN_COLOR, roughness: 0.6 });
    this.bodyMat = new THREE.MeshStandardMaterial({ color: '#0c0e14', roughness: 0.5, metalness: 0.05 });
    this.bodyGeo = new RoundedBoxGeometry(0.96, 0.96, 0.96, 4, 0.085); // chamfered plastic body
    this.stickerGeo = new THREE.ShapeGeometry(roundedRectShape(0.78, 0.14), 6);

    // 26 cubies (the hidden core at 0,0,0 is not built).
    this.cubies = new Map();
    for (let x = -1; x <= 1; x++) for (let y = -1; y <= 1; y++) for (let z = -1; z <= 1; z++) {
      if (x === 0 && y === 0 && z === 0) continue;
      const g = new THREE.Group();
      g.position.set(x, y, z);
      g.userData.pos = [x, y, z];
      g.add(new THREE.Mesh(this.bodyGeo, this.bodyMat));
      this.cubies.set(`${x},${y},${z}`, g);
      this.root.add(g);
    }

    // 54 stickers: only on outward faces, sitting just inside the bevelled body edge (recessed look).
    // Inner faces get no sticker so they stay black plastic.
    const zAxis = new THREE.Vector3(0, 0, 1);
    this.stickers = FACELET_GEOM.map((geo) => {
      const m = new THREE.Mesh(this.stickerGeo, this.unknownMat);
      const n = new THREE.Vector3(...geo.normal);
      m.position.copy(n).multiplyScalar(0.4805);
      m.quaternion.setFromUnitVectors(zAxis, n);
      this.cubies.get(geo.pos.join(',')).add(m);
      return m;
    });

    this.paint(getFacelets());

    this.resizeObs = new ResizeObserver(() => this.resize());
    this.resizeObs.observe(container);
    this.resize();
    this.loop = this.loop.bind(this);
    this.raf = requestAnimationFrame(this.loop);
  }

  resize() {
    const w = Math.max(this.container.clientWidth, 1);
    const h = Math.max(this.container.clientHeight, 1);
    this.renderer.setSize(w, h, false);
    this.renderer.domElement.style.width = w + 'px';
    this.renderer.domElement.style.height = h + 'px';
    this.camera.aspect = w / h;
    // Keep the whole cube in frame on narrow/portrait containers.
    this.camera.fov = w / h < 1 ? 36 / Math.max(w / h, 0.62) : 36;
    this.camera.updateProjectionMatrix();
  }

  paint(facelets) {
    for (let i = 0; i < 54; i++) this.stickers[i].material = this.materials[facelets[i]] || this.unknownMat;
  }

  /** Re-sync colours with the logical state; ignored while a turn is in flight (finish() repaints). */
  sync(facelets) {
    if (!this.anim) this.paint(facelets ?? this.getFacelets());
  }

  /** Animate one move; resolves when done. `next` = logical state after the move. */
  animate(move, durationMs, next) {
    this.finish(); // never overlap two turns
    const { axis, turns } = moveSpec(move);
    return new Promise((resolve) => {
      if (!(durationMs > 0)) {
        this.paint(next ?? this.getFacelets());
        resolve();
        return;
      }
      const cubies = [...this.cubies.values()].filter((c) => {
        const p = c.userData.pos;
        return p[0] * axis[0] + p[1] * axis[1] + p[2] * axis[2] === 1;
      });
      for (const c of cubies) this.pivot.add(c);
      this.anim = {
        cubies, resolve, next,
        start: performance.now(),
        duration: durationMs * (Math.abs(turns) === 2 ? 1.35 : 1),
        axis: new THREE.Vector3(...axis),
        angle: -turns * (Math.PI / 2), // clockwise seen from outside = negative about the outward axis
      };
    });
  }

  /** Snap any in-flight turn to its exact end state. */
  finish() {
    const a = this.anim;
    if (!a) return;
    this.anim = null;
    this.pivot.quaternion.identity();
    this.pivot.rotation.set(0, 0, 0);
    for (const c of a.cubies) this.root.add(c);
    this.paint(a.next ?? this.getFacelets());
    a.resolve();
  }

  resetView() {
    this.controls.reset?.();
    this.camera.position.set(...HOME_POSITION);
    this.camera.up.set(0, 1, 0);
    this.controls.target.set(0, 0, 0);
    this.controls.update();
  }

  loop(now) {
    if (this.disposed) return;
    this.raf = requestAnimationFrame(this.loop);
    const a = this.anim;
    if (a) {
      const t = Math.min((now - a.start) / a.duration, 1);
      this.pivot.setRotationFromAxisAngle(a.axis, a.angle * easeInOut(t));
      if (t >= 1) this.finish();
    }
    this.controls.update();
    this.renderer.render(this.scene, this.camera);
  }

  dispose() {
    this.disposed = true;
    cancelAnimationFrame(this.raf);
    this.finish();
    this.resizeObs.disconnect();
    this.controls.dispose();
    this.bodyGeo.dispose();
    this.stickerGeo.dispose();
    this.bodyMat.dispose();
    this.unknownMat.dispose();
    Object.values(this.materials).forEach((m) => m.dispose());
    this.renderer.dispose();
    this.renderer.domElement.remove();
  }
}

/**
 * Props: facelets (logical state shown whenever no turn is animating), onError(text).
 * Ref API: animateMove(move, ms, nextFacelets) -> Promise<void>, finish(), resetView().
 */
const CubeViewer = forwardRef(function CubeViewer({ facelets, onError }, ref) {
  const mountRef = useRef(null);
  const ctlRef = useRef(null);
  const faceletsRef = useRef(facelets);
  const onErrorRef = useRef(onError);
  faceletsRef.current = facelets;
  onErrorRef.current = onError;

  useImperativeHandle(ref, () => ({
    animateMove: (move, ms, next) => (ctlRef.current ? ctlRef.current.animate(move, ms, next) : Promise.resolve()),
    finish: () => ctlRef.current?.finish(),
    resetView: () => ctlRef.current?.resetView(),
  }), []);

  useEffect(() => {
    let ctl;
    try {
      ctl = new CubeController(mountRef.current, () => faceletsRef.current);
    } catch (err) {
      onErrorRef.current?.('3D view unavailable (WebGL failed): ' + (err?.message ?? err));
      return undefined;
    }
    ctlRef.current = ctl;
    return () => { ctl.dispose(); ctlRef.current = null; };
  }, []);

  useEffect(() => { ctlRef.current?.sync(facelets); }, [facelets]);

  return <div ref={mountRef} className="h-full w-full cursor-grab touch-none active:cursor-grabbing" aria-label="3D Rubik's cube - drag to rotate" />;
});

export default CubeViewer;
