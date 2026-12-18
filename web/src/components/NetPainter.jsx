import { useRef } from 'react';
import { FACE_CHARS, CENTER_INDEX } from '../cube/cubeLogic.js';
import { COLORS, COLOR_NAMES } from '../cube/colors.js';

// Standard cross: face -> [col, row] in a 4x3 grid of faces (U above; L F R B middle; D below).
const LAYOUT = { U: [1, 0], L: [0, 1], F: [1, 1], R: [2, 1], B: [3, 1], D: [1, 2] };

/**
 * Click or drag to paint stickers with `brush`. Centres are locked.
 * Dragging uses pointer capture + elementFromPoint so it also works on touch screens.
 */
export default function NetPainter({ facelets, brush, onPaint, disabled }) {
  const dragging = useRef(false);

  const paintAt = (x, y) => {
    const el = document.elementFromPoint(x, y);
    const idx = el?.dataset?.idx;
    if (idx !== undefined) onPaint(Number(idx));
  };

  const onPointerDown = (e) => {
    if (disabled || e.button > 0) return;
    dragging.current = true;
    e.currentTarget.setPointerCapture?.(e.pointerId);
    paintAt(e.clientX, e.clientY);
  };
  const onPointerMove = (e) => { if (dragging.current && !disabled) paintAt(e.clientX, e.clientY); };
  const end = (e) => {
    dragging.current = false;
    e.currentTarget.releasePointerCapture?.(e.pointerId);
  };

  return (
    <div
      className={`grid touch-none select-none gap-1.5 ${disabled ? 'opacity-60' : ''}`}
      style={{ gridTemplateColumns: 'repeat(4, 1fr)', gridTemplateRows: 'repeat(3, 1fr)', maxWidth: 400 }}
      onPointerDown={onPointerDown}
      onPointerMove={onPointerMove}
      onPointerUp={end}
      onPointerCancel={end}
      role="group"
      aria-label="Cube net"
    >
      {FACE_CHARS.split('').map((face, fi) => {
        const [gc, gr] = LAYOUT[face];
        return (
          <div
            key={face}
            className="grid grid-cols-3 gap-[3px] rounded-md bg-slate-800/80 p-[3px]"
            style={{ gridColumn: gc + 1, gridRow: gr + 1 }}
          >
            {Array.from({ length: 9 }, (_, n) => {
              const idx = fi * 9 + n;
              const ch = facelets[idx];
              const isCenter = CENTER_INDEX.includes(idx);
              return (
                <div
                  key={idx}
                  data-idx={isCenter ? undefined : idx}
                  title={`${face}${n + 1}: ${COLOR_NAMES[ch] || 'unknown'}${isCenter ? ' (centre, locked)' : ''}`}
                  className={`aspect-square rounded-[3px] ${
                    isCenter ? 'cursor-not-allowed ring-1 ring-inset ring-black/50' : 'cursor-pointer hover:brightness-110'
                  }`}
                  style={{ background: COLORS[ch] || '#475569' }}
                >
                  {isCenter && <span className="block h-full w-full rounded-[3px] bg-[radial-gradient(circle,rgba(0,0,0,.35)_0_14%,transparent_16%)]" />}
                </div>
              );
            })}
          </div>
        );
      })}
    </div>
  );
}
