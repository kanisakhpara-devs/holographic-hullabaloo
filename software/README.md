# Hullabaloo companion app

Laptop side of Holographic Hullabaloo: Whisper speech to text, Gemma 3 4B (Ollama), Kokoro TTS, browser UI.

## Run (Windows)
1. Python 3.11, Ollama, `ollama pull gemma3:4b`
2. `SETUP.cmd` once
3. `DEV.cmd` (real models) or `DEV_MOCK.cmd` (fake models, no GPU), UI at http://localhost:5000
4. Ctrl+Space to talk

Models, settings, memory and logs: `%APPDATA%\HolographicHullabaloo`.
Kokoro on GPU: `py -3.11 -m pip install torch --index-url https://download.pytorch.org/whl/cu124`

## Folders
- `companion/` backend (FastAPI + WebSocket), entry point `server.py`
- `ui/` browser UI
- `tools/face/` face sheet and LED face builders
- `tests/` `software\.venv\Scripts\python.exe -m pytest software\tests`

Device protocol: `docs/PROTOCOL.md`.

Built with heavy AI help (Claude); see the AI usage section of the main README.
