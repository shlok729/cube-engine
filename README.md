<div align="center">

# 🧊 CubeEngine

**An interactive 3D Rubik's Cube solver powered by a from-scratch C++20 implementation of Kociemba's Two-Phase algorithm, compiled to WebAssembly and running entirely in your browser.**

[![Live Demo](https://img.shields.io/badge/Live%20Demo-cube--engine--indol.vercel.app-000000?style=for-the-badge&logo=vercel)](https://cube-engine-indol.vercel.app)

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![WebAssembly](https://img.shields.io/badge/WebAssembly-Emscripten-654FF0?logo=webassembly&logoColor=white)
![React](https://img.shields.io/badge/React-19-61DAFB?logo=react&logoColor=black)
![Three.js](https://img.shields.io/badge/Three.js-WebGL-000000?logo=threedotjs&logoColor=white)
![Vite](https://img.shields.io/badge/Vite-8-646CFF?logo=vite&logoColor=white)
![Tailwind](https://img.shields.io/badge/Tailwind-4-06B6D4?logo=tailwindcss&logoColor=white)

### 🔗 [Try it live → cube-engine-indol.vercel.app](https://cube-engine-indol.vercel.app)

</div>

---

## 📖 Overview

CubeEngine lets you scramble or paint a Rubik's Cube, validates that the configuration is physically reachable, solves it with a Two-Phase search, and plays the solution back as an animated 3D cube.

The interesting part is the engineering: the solver is a dependency-free **C++20** engine (STL only). The same source is compiled to **WebAssembly** with Emscripten and runs inside a **Web Worker**, so the UI stays responsive while the search runs. There is **no backend, database or auth**; everything executes client-side.

## ✨ Features

- **Two-Phase solver** in C++20 with iterative-deepening search and pruning tables.
- **Anytime search with a time budget** (50 ms / 250 ms / 1000 ms in the UI). It returns the first solution found, then keeps looking for shorter ones until the budget runs out.
- **Interactive 3D cube** (Three.js): drag to rotate, animated face turns, reset-view button.
- **Two input methods**: a 2D net with a colour paint brush, or a raw 54-character facelet string (copy/paste supported).
- **Scramble tools**: type any Singmaster sequence, or hit **Randomize** for a random 25-move scramble.
- **Solution playback**: play/pause, step forward/back, adjustable speed.
- **Strict validation with human-readable errors**: wrong length, bad characters, swapped centres, colour counts, impossible corners/edges, duplicate pieces, twisted corner, flipped edge and permutation-parity errors.
- **Solve statistics** shown in the UI: move count, Phase 1/Phase 2 split, solve time and nodes searched.
- **Native ↔ WASM parity tests** to prove the browser build behaves like the native one.

## 🧰 Tech Stack

| Layer | Technology |
| --- | --- |
| Solver engine | C++20, STL only (no external dependencies) |
| WebAssembly | Emscripten (`em++`), `MODULARIZE`, exported C API |
| Concurrency | Classic Web Worker (`importScripts`) |
| Frontend | React 19, Vite, Tailwind CSS 4, lucide-react |
| 3D | Three.js (vanilla, mounted inside a React ref) with `OrbitControls` |
| Testing | `node --test`, custom C++ test/benchmark driver, native-vs-WASM parity script |
| Hosting | Vercel (static) |

## 🏗️ Architecture

```mermaid
flowchart LR
    subgraph Browser
        UI["React UI<br/>(App.jsx, NetPainter)"]
        VIEW["Three.js CubeViewer<br/>(3D + animation)"]
        CLIENT["solverClient.js"]
        subgraph Worker["Web Worker (solver.worker.js)"]
            WASM["cube_engine.wasm<br/>C++20 engine"]
        end
    end

    UI <--> VIEW
    UI --> CLIENT
    CLIENT -- "postMessage {validate | solve}" --> Worker
    Worker -- "JSON result" --> CLIENT
    CLIENT --> UI
```

### Request flow

```mermaid
sequenceDiagram
    participant U as User
    participant R as React UI
    participant W as Web Worker
    participant E as WASM Engine

    W->>E: init_tables() (on startup)
    E-->>W: {"ok":true,"initMs":...}
    W-->>R: ready
    U->>R: Scramble / paint cube
    R->>W: validate (54-char facelets)
    W->>E: validate_cube()
    E-->>R: ok / explicit error
    U->>R: Solve (budget ms)
    R->>W: solve (facelets, budget)
    W->>E: solve_cube()
    E-->>R: solution + stats
    R->>U: Animated 3D playback
```

### Canonical facelet format

Every layer (C++, WASM, 2D net, 3D cube) shares one 54-character `URFDLB` string, nine stickers per face in the order U, R, F, D, L, B:

```
UUUUUUUUU RRRRRRRRR FFFFFFFFF DDDDDDDDD LLLLLLLLL BBBBBBBBB    <- solved state
0..8      9..17     18..26    27..35    36..44    45..53
```

Moves are standard Singmaster notation: `U R F D L B`, with `2` for a half turn and `'` for a counter-clockwise quarter turn (18 moves total).

## 🧠 The Two-Phase Algorithm

Herbert Kociemba's algorithm splits the huge search space (about 4.3 × 10¹⁹ states) into two much smaller searches that are each guided by pruning tables.

```mermaid
flowchart LR
    S["Scrambled cube"] --> P1["<b>Phase 1</b><br/>All 18 moves<br/>Goal: reach subgroup G1"]
    P1 --> G1["Cube in G1<br/>(edges oriented, corners oriented,<br/>UD-slice edges in slice)"]
    G1 --> P2["<b>Phase 2</b><br/>10 moves: U U2 U' D D2 D' R2 L2 F2 B2<br/>Goal: solved"]
    P2 --> D["Solved"]
```

**Phase 1** searches with all 18 moves until the cube lies in the subgroup G1, which is defined by three coordinates reaching zero:

| Coordinate | Size | Meaning |
| --- | --- | --- |
| Twist | 3⁷ = 2187 | Corner orientation |
| Flip | 2¹¹ = 2048 | Edge orientation |
| Slice | C(12,4) = 495 | Positions of the four UD-slice edges |

**Phase 2** stays inside G1 using only the 10 moves that preserve it, and solves permutation using:

| Coordinate | Size | Meaning |
| --- | --- | --- |
| Corner permutation | 8! = 40320 | Where the 8 corners are |
| UD-edge permutation | 8! = 40320 | Where the 8 non-slice edges are |
| Slice-edge permutation | 4! = 24 | Order of the 4 slice edges |

### How this implementation works

- **Move tables are derived programmatically** from `CubieCube` multiplications, never hand-coded.
- **Pruning tables** are built at startup by layered BFS (`twist×slice`, `flip×slice`, `cp×sliceEp`, `udEp×sliceEp`), stored as 4-bit nibbles. The heuristic is the max of the two tables per phase.
- **Iterative deepening (IDA\*)** in Phase 1; for every Phase 1 solution, Phase 2 is attempted (depth capped at 18).
- **Anytime behaviour**: after the first full solution, the search tightens the bound (`d1 + d2 < best`) and continues until the time budget expires or nothing shorter can exist. The first solution is always completed, even if it exceeds the budget.
- **Redundancy pruning**: consecutive moves on the same face (and ordered opposite-face pairs) are skipped.

## 🔌 C++ → WebAssembly Integration

`engine/wasm_api.cpp` exposes three C functions (`extern "C"` + `EMSCRIPTEN_KEEPALIVE`) that return JSON strings backed by a `static std::string`, so no manual memory management is needed in JavaScript.

| Function | Returns |
| --- | --- |
| `init_tables()` | `{"ok":true,"initMs":...}` |
| `validate_cube(facelets)` | `{"ok":true}` or `{"ok":false,"error":"..."}` |
| `solve_cube(facelets, budget_ms)` | `{"ok":true,"solution":"...","moveCount":..,"phase1Moves":..,"phase2Moves":..,"solveMs":..,"nodesSearched":..}` or `{"ok":false,"error":"..."}` |

`scripts/build_wasm.ps1` runs `em++ -O3 -std=c++20` with `-sMODULARIZE=1 -sEXPORT_NAME=createCubeEngine -sENVIRONMENT=web,worker -sALLOW_MEMORY_GROWTH=1`, emitting `cube_engine.js` and `cube_engine.wasm` into `web/public/wasm/`. The classic worker `web/public/solver.worker.js` loads the module with `importScripts('/wasm/cube_engine.js')`, initialises the tables once, and answers `validate` / `solve` messages. `web/vercel.json` serves `.wasm` files as `application/wasm`.

The compiled WASM artifacts are committed, so you can run the web app without installing Emscripten.

## 📁 Project Structure

```
cube-engine/
├── engine/                     # Pure C++20 solver (STL only)
│   ├── defs.{hpp,cpp}          # Faces, moves, facelet layout, piece tables
│   ├── cubie.{hpp,cpp}         # CubieCube representation & multiplication
│   ├── coords.{hpp,cpp}        # Coordinates and derived move tables
│   ├── pruning.{hpp,cpp}       # BFS-built pruning tables (4-bit packed)
│   ├── search.{hpp,cpp}        # Two-Phase IDA* search
│   ├── validator.{hpp,cpp}     # Facelet validation with explicit errors
│   ├── wasm_api.cpp            # Emscripten C API (init/validate/solve)
│   ├── bench.cpp               # Native tests + 1000-scramble benchmark
│   ├── solve_cli.cpp           # Native reference CLI for parity testing
│   └── benchmark-results.txt   # Saved output of a benchmark run
├── scripts/
│   ├── build_wasm.ps1          # Builds the WASM module into web/public/wasm
│   └── test_wasm_parity.mjs    # Native vs WASM parity test
├── web/                        # React + Vite + Tailwind + Three.js app
│   ├── public/
│   │   ├── solver.worker.js    # Web Worker hosting the WASM module
│   │   └── wasm/               # cube_engine.js / cube_engine.wasm
│   ├── src/
│   │   ├── App.jsx             # Main UI
│   │   ├── components/NetPainter.jsx
│   │   └── cube/               # CubeViewer (Three.js), cubeLogic, solverClient, colors
│   ├── test/cubeLogic.test.mjs # JS cube model vs native engine tests
│   └── vercel.json
└── README.md
```

## 🚀 Installation & Setup

### Prerequisites

| Tool | Needed for |
| --- | --- |
| Node.js + npm | Running the web app (required) |
| `g++` with C++20 support | Native engine, benchmark, parity tests (optional) |
| [Emscripten](https://emscripten.org/) (`em++`) and PowerShell | Rebuilding the WASM module (optional) |

```bash
git clone https://github.com/shlok729/cube-engine.git
cd cube-engine/web
npm install
```

## ▶️ Running Locally

```bash
cd web
npm run dev        # start the Vite dev server
npm run build      # production build -> web/dist
npm run preview    # preview the production build
```

### Rebuilding the WebAssembly module (optional)

```powershell
# After activating emsdk so that em++ is on PATH
./scripts/build_wasm.ps1
```

## 🧪 Testing & Benchmarks

### Web / cube-logic tests

```bash
cd web
npm test           # node --test test/cubeLogic.test.mjs
```

Checks that the JavaScript cube model matches the native engine's facelet mapping, all 18 single moves, scrambled sequences, inverses and cycles, 300 random scrambles, and the explicit error messages of the facelet pre-check.

### Native engine tests and benchmark

```bash
g++ -O3 -std=c++20 -Wall -Wextra engine/defs.cpp engine/cubie.cpp engine/coords.cpp \
    engine/pruning.cpp engine/search.cpp engine/validator.cpp engine/bench.cpp -o engine/bench.exe

engine/bench.exe [budget_ms=50] [scrambles=1000]
```

`bench.cpp` verifies coordinates, single moves, known algorithms, validator rejections, and an independent 3D geometric oracle, then solves random scrambles and reports statistics.

### Native ↔ WASM parity

```bash
g++ -O3 -std=c++20 engine/defs.cpp engine/cubie.cpp engine/coords.cpp engine/pruning.cpp \
    engine/search.cpp engine/validator.cpp engine/solve_cli.cpp -o engine/solve_cli.exe
./scripts/build_wasm.ps1
node scripts/test_wasm_parity.mjs
```

The script feeds five fixed scrambles to both the native CLI and the compiled WASM module with a zero budget (deterministic first solution) and compares the results.

### Recorded benchmark run

From the committed [`engine/benchmark-results.txt`](engine/benchmark-results.txt) (1000 random scrambles, seed 12345, 50 ms budget). Numbers depend on hardware and are specific to that run:

| Metric | Result |
| --- | --- |
| Scrambles solved / failed | 1000 / 0 |
| Moves avg / min / max | 20.48 / 16 / 26 |
| Solve time p50 / p95 / p99 | 50.07 / 50.24 / 53.15 ms |
| Avg nodes explored | 381,555 |
| Table init time | 233.2 ms |
| Pruning table RAM | ≈ 1.92 MB |
| Internal checks passed / failed | 38 / 0 |

> Solve times sit at the budget because the search keeps hunting for shorter solutions until the budget expires; they are not time-to-first-solution.

## 🔮 Future Improvements

- Add an optimal / shorter-solution mode with a larger budget or a multi-threaded search.
- Provide a CI workflow (GitHub Actions) that builds the engine with `-Wall -Wextra`, runs the benchmark, JS tests and the parity check.
- Add camera-based or image-based colour scanning for entering a real cube.
- Add a bash/Makefile equivalent of `build_wasm.ps1` for non-Windows contributors.
- Persist and share scrambles via URL.
- Cache pruning tables (e.g. IndexedDB) to cut start-up time.

## 📄 License

No license file is currently included in the repository.
