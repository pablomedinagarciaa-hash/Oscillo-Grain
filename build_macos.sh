#!/bin/bash
set -e
echo "=== OSCILLO-GRAIN // COMPILADOR AUTOMATICO VST3 & AU (macOS) ==="
cmake -B build -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release --target OscilloGrain_VST3 OscilloGrain_AU OscilloGrain_Standalone -j
echo ""
echo "[LISTO!] Plugins generados:"
echo "  VST3: build/OscilloGrain_artefacts/Release/VST3/OSCILLO-GRAIN.vst3"
echo "  AU:   build/OscilloGrain_artefacts/Release/AU/OSCILLO-GRAIN.component"
