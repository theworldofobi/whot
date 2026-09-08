/**
 * Central config for API and WebSocket base URLs.
 * - Local dev: leave unset; game.js uses current origin and /ws.
 * - Production (Fly.io/GitHub Pages): inject via runtime-config.injected.js
 *   or set window.WHOT_CONFIG before loading game.js.
 * Expected shape: { apiBase?: string, wsUrl?: string }
 * - apiBase: e.g. "https://your-app.fly.dev" (no trailing slash)
 * - wsUrl: e.g. "wss://your-app.fly.dev/ws"
 */
window.WHOT_CONFIG = window.WHOT_CONFIG || {};
