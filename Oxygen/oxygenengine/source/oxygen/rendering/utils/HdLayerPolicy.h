// GPL-3.0-or-later, EtherealProject3D 2026. Render-only inspector policy.
#pragma once
namespace hdlayer {
inline bool plane(int mode,int index,bool priority) {
 return mode < 2 || (mode <= 5 && index == (mode >= 4 ? 1 : 0) && priority == ((mode & 1) != 0));
}
inline bool sprite(int mode,bool hd,int queue,bool priority) {
 if (mode == 0) return true;
 if (mode == 1) return !hd;
 if (mode <= 5) return false;
 if (mode <= 7) return !hd && priority == (mode == 7);
 return hd && queue == (mode == 8 ? 0x1001 : mode == 9 ? 0x2001 : 0x4001);
}
inline bool depth(bool hd,bool priority) { return hd && priority; }
}
