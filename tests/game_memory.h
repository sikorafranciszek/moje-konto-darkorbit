// Objects laid out in memory as the real game has them, for tests. First: place = VirtualAlloc(...), all of them are made there.
#pragma once
#include <windows.h>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static BYTE* place;
static size_t used = 4096;
static BYTE* make(size_t size) { BYTE* p = place + used; used += (size + 31) & ~31ull; return p; }
template <class T> static void put(BYTE* o, int at, T v) { memcpy(o + at, &v, sizeof v); }
static BYTE* text(const char* s) { BYTE *o = make(40), *b = make(strlen(s) + 1); memcpy(b, s, strlen(s)); put(o, 0x10, b); put(o, 0x20, (int) strlen(s)); return o; }
static BYTE* object(const char* kind, size_t size) {
    static std::map<std::string, BYTE*> tables;
    BYTE*& t = tables[kind];
    if (!t) { t = make(0x40); BYTE* traits = make(0x100); put(t, 0x28, traits); put(traits, 0x90, text(kind)); }
    BYTE* o = make(size);
    put(o, 0x10, t);
    return o;
}
static BYTE* tagged(BYTE* o, int tag) { return o + tag; }
static BYTE* point(double x, double y) { BYTE* p = object("PointLite", 0x30); put(p, 0x20, x); put(p, 0x28, y); return p; }
static BYTE* value(double v) { BYTE* b = object("BindableInt", 0x40); put(b, 0x38, v); return b; }
static BYTE* list(const char* kind, const std::vector<BYTE*>& items) { BYTE *v = object(kind, 0x40), *l = make(0x10 + items.size() * 8 + 8); put(v, 0x30, l); put(v, 0x38, (int) items.size()); for (size_t i = 0; i < items.size(); i++) put(l, 0x10 + (int) i * 8, tagged(items[i], 1)); return v; }
static BYTE* thing(const char* kind, int id, double x, double y, const char* look) {
    BYTE* o = object(kind, 0x120);
    put(o, 0x38, id);
    put(o, 0x40, point(x, y));
    BYTE *draw = object("UberDisplayTrait", 0x60), *pattern = make(0x40), *node = make(0x40), *attributes = make(0x40), *items = make(0x40), *first = make(0x40);
    put(draw, 0x40, pattern); put(pattern, 0x20, node); put(node, 0x18, attributes); put(attributes, 0x08, items); put(items, 0x10, first); put(first, 0x18, text(look));
    BYTE *hit = object("MouseHitAreaTrait", 0x80); put(hit, 0x28, 25); put(hit, 0x78, point(640, 360));
    put(o, 0x30, list("Vector.<Trait>", {draw, hit}));
    return o;
}
static BYTE* window(double x, double y, double w, double h, bool open) {
    BYTE *o = object("SimpleWindow", 0x200), *info = object("FeatureWindowVO", 0x80), *at = make(0x60);
    put(o, 496, info); put(o, 72, at); put(at, 88, (int) (x * 20)); put(at, 92, (int) (y * 20)); put(info, 32, (int) open); put(info, 80, point(w, h));
    return o;
}

// Flash's records of what it displays, one in another and beside each other
static BYTE* shown(BYTE* owner, double x, double y, const std::vector<BYTE*>& inside = {}) {
    BYTE* s = make(0x100);
    put(s, 0x58, (int) (x * 20)); put(s, 0x5C, (int) (y * 20)); put(s, 0xD8, owner); put(s, 0x3C, 0x10 /* seen */);
    for (size_t i = 0; i < inside.size(); i++) { put(i ? inside[i - 1] : s, i ? 0x18 : 0x20, inside[i]); put(inside[i], 0x10, s); }
    return s;
}
