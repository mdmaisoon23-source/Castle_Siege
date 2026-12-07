# Castle Siege clone: agent rules
Goal: a desktop C++ (SDL2/OpenGL) game that plays and looks like Age of Empires: Castle Siege (base building + war). Personal project, do not publish with original art/audio.
- Plan first. Write plan in docs/plan.md, then build phase by phase.
- Subagents write the code: gameplay, ui, engine. tester verifies. The primary agent only delegates and reviews.
- Build: `cmake -S . -B build && cmake --build build -j4`. Run headless: `scripts/run_headless.sh`.
- Test through the game MCP server (scripts/game_mcp.py): start, click, screenshot, record. Do not claim a fix without a screenshot or test output.
- After every small step: `git add -A && git commit && git push origin clone-build` and append to docs/progress.md.
- Never touch main. Never commit secrets.
- Data (costs, times, stats) comes from docs/spec/*.md (from the fandom wiki), not guessed.
