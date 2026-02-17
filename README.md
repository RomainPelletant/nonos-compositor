# Nonos Compositor

Minimal Wayland compositor for the Nonos OS.

## Build
```bash
meson setup build
ninja -C build

WLR_BACKENDS=wayland ./build/nonos-compositor

---

# 📘 18️⃣ `docs/ARCHITECTURE.md`

```md
# Architecture

Nonos compositor is a minimal wlroots-based Wayland compositor.

Goals:
- minimal
- fast
- predictable
- shell-driven
- GPU-first
- no toolkit