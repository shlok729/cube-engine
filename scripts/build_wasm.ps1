# Builds engine -> web/public/wasm/cube_engine.{js,wasm}. Requires em++ on PATH (run emsdk_env.ps1 first).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'web/public/wasm'
New-Item -ItemType Directory -Force -Path $out | Out-Null

if (-not (Get-Command em++ -ErrorAction SilentlyContinue)) {
    throw 'em++ not found on PATH. Run emsdk_env.ps1 (emsdk activate latest) first.'
}

Push-Location $root
try {
    $sources = 'engine/defs.cpp', 'engine/cubie.cpp', 'engine/coords.cpp', 'engine/pruning.cpp', 'engine/search.cpp', 'engine/validator.cpp', 'engine/wasm_api.cpp'
    $flags = @(
        '-O3', '-std=c++20',
        '-sMODULARIZE=1', '-sEXPORT_NAME=createCubeEngine',
        '-sENVIRONMENT=web,worker', '-sALLOW_MEMORY_GROWTH=1',
        '-sEXPORTED_FUNCTIONS=_init_tables,_validate_cube,_solve_cube',
        '-sEXPORTED_RUNTIME_METHODS=ccall',
        '-o', 'web/public/wasm/cube_engine.js'
    )
    & em++ @sources @flags
    if ($LASTEXITCODE -ne 0) { throw "em++ failed with exit code $LASTEXITCODE" }
    Write-Host "Built $out/cube_engine.js + cube_engine.wasm"
} finally { Pop-Location }
