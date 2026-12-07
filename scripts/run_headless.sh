#!/bin/bash
# Runs the game on a virtual screen with software GL. Usage: scripts/run_headless.sh [seconds]
export LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 MESA_GLSL_VERSION_OVERRIDE=330 DISPLAY=${DISPLAY:-:99} XDG_RUNTIME_DIR=/tmp/xdg
mkdir -p /tmp/xdg
pgrep Xvfb >/dev/null || { setsid nohup Xvfb $DISPLAY -screen 0 1280x720x24 >/tmp/xvfb.log 2>&1 & sleep 1; }
exec timeout "${1:-30}" ./build/CastleSiege
