#include "app/widescreen.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/wide.h"

namespace spe::app {

int wide_margin(int w, double aspect) {
    if (!(aspect > 4.0 / 3.0)) return 0;
    // Even, so the VDP1's mesh (a checkerboard by dot parity) keeps its phase on the 4:3 screen.
    return 2 * int(std::lround((double(w) * aspect / (4.0 / 3.0) - w) / 4.0));
}

int wide_margin(int w, int rows, double aspect) {
    if (rows <= 0) return 0;
    const double base = 4.0 / 3.0 * 240.0 / double(rows);  // the TV's dot shape: `rows` lines at their 4:3 share
    if (!(aspect > base)) return 0;
    return 2 * int(std::lround((double(w) * aspect / base - w) / 4.0));
}

std::uint32_t vdp2_hud_layers(const std::uint8_t* regs) {
    const auto reg = [regs](int off) { return unsigned(regs[off] << 8 | regs[off + 1]); };
    unsigned sprite = 0;
    for (int i = 0; i < 8; ++i) sprite = std::max(sprite, unsigned(regs[0xf0 + i] & 7));
    const unsigned bgon = reg(0x20);
    std::uint32_t mask = 0;
    for (int n = 0; n < 4; ++n) {
        const unsigned prio = (reg(n < 2 ? 0xf8 : 0xfa) >> ((n & 1) * 8)) & 7;
        if ((bgon >> n) & 1 && prio > sprite) mask |= 1u << n;
    }
    return mask;
}

namespace {

// The screen boxes of the non-empty characters of HUD layer n (cell mode, integer scroll; as vdp2.hlsl's nbg and
// pattern_dot address them): a character is empty when all its data is 0 (every dot transparent). (Stratos's.)
void hud_cells(const std::uint8_t* regs, const std::uint8_t* vram, int n, int w, int h,
               std::vector<std::array<int, 4>>& out) {
    const auto reg = [regs](unsigned off) { return unsigned(regs[off] << 8 | regs[off + 1]); };
    const auto bits = [](unsigned v, unsigned lo, unsigned k) { return (v >> lo) & ((1u << k) - 1u); };
    const auto v16 = [vram](unsigned a) {
        a &= 0x7fffe;
        return unsigned(vram[a] << 8 | vram[a + 1]);
    };
    const unsigned chctla = reg(0x28), chctlb = reg(0x2a);
    unsigned colors, char_size;
    bool bitmap = false;
    if (n == 0) colors = bits(chctla, 4, 3), char_size = bits(chctla, 0, 1), bitmap = bits(chctla, 1, 1) != 0;
    else if (n == 1) colors = bits(chctla, 12, 2), char_size = bits(chctla, 8, 1), bitmap = bits(chctla, 9, 1) != 0;
    else if (n == 2) colors = bits(chctlb, 1, 1), char_size = bits(chctlb, 0, 1);
    else colors = bits(chctlb, 5, 1), char_size = bits(chctlb, 4, 1);
    if (bitmap) {  // (no HUD uses one): the whole layer as one box
        out.push_back({0, 0, w - 1, h - 1});
        return;
    }
    unsigned sx, sy;
    if (n < 2) sx = bits(reg(0x70 + n * 0x10), 0, 11), sy = bits(reg(0x74 + n * 0x10), 0, 11);
    else sx = bits(reg(0x90 + (n - 2) * 4), 0, 11), sy = bits(reg(0x92 + (n - 2) * 4), 0, 11);
    const unsigned pncn = reg(0x30 + n * 2);
    const bool one_word = (pncn >> 15) & 1;
    const unsigned plsz = bits(reg(0x3a), n * 2, 2);
    const unsigned cells_per_row = char_size ? 32 : 64;
    const unsigned page_bytes = cells_per_row * cells_per_row * (one_word ? 2 : 4);
    const unsigned plane_w = (plsz & 1) ? 1024 : 512, plane_h = plsz >= 2 ? 1024 : 512;
    const unsigned cell_px = char_size ? 16 : 8;
    const unsigned units = colors == 0 ? 1 : colors == 1 ? 2 : colors <= 3 ? 4 : 8;
    const unsigned char_bytes = units * 0x20 * (char_size ? 4 : 1);
    for (int y0 = -int(sy % cell_px); y0 < h; y0 += int(cell_px))
        for (int x0 = -int(sx % cell_px); x0 < w; x0 += int(cell_px)) {
            const unsigned ppx = sx + unsigned(x0), ppy = sy + unsigned(y0);
            const unsigned mx = ppx % (plane_w * 2), my = ppy % (plane_h * 2);
            const unsigned plane = (my / plane_h) * 2 + (mx / plane_w);
            const unsigned mp_reg = reg(0x40 + n * 4 + (plane >= 2 ? 2 : 0));
            unsigned map = (bits(reg(0x3c), n * 4, 3) << 6) | bits(mp_reg, (plane & 1) * 8, 6);
            if (plsz & 1) map &= ~1u;
            if (plsz >= 2) map &= ~2u;
            const unsigned lx = mx % plane_w, ly = my % plane_h;
            const unsigned page = (ly / 512) * (plane_w / 512) + (lx / 512);
            const unsigned cx = (lx % 512) / cell_px, cy = (ly % 512) / cell_px;
            const unsigned pn = map * page_bytes + page * page_bytes + (cy * cells_per_row + cx) * (one_word ? 2 : 4);
            const unsigned w0 = v16(pn);
            unsigned charnum;
            if (!one_word) {
                charnum = v16(pn + 2) & 0x7fff;
            } else {
                const unsigned scn = bits(pncn, 0, 5);
                if (!((pncn >> 14) & 1)) {
                    const unsigned cn = w0 & 0x3ff;
                    charnum = char_size == 0 ? ((scn << 10) | cn) : (((scn >> 2) << 12) | (cn << 2) | (scn & 3));
                } else {
                    const unsigned cn = w0 & 0xfff;
                    charnum = char_size == 0 ? (((scn >> 2) << 12) | cn) : (((scn >> 4) << 14) | (cn << 2) | (scn & 3));
                }
            }
            const unsigned base = (charnum * 0x20) & 0x7ffff;
            bool any = false;
            for (unsigned i = 0; i < char_bytes && !any; ++i) any = vram[(base + i) & 0x7ffff] != 0;
            if (!any) continue;
            out.push_back({std::max(x0, 0), std::max(y0, 0), std::min(x0 + int(cell_px) - 1, w - 1),
                           std::min(y0 + int(cell_px) - 1, h - 1)});
        }
}

}  // namespace

void wide_hud_cells(const std::uint8_t* regs, const std::uint8_t* vram, std::uint32_t layers, int w, int h,
                    std::vector<std::array<int, 4>>& out) {
    out.clear();
    for (int n = 0; n < 4; ++n)
        if ((layers >> n) & 1) hud_cells(regs, vram, n, w, h, out);
}

std::vector<bool> full_rows(const std::vector<std::array<int, 4>>& boxes, int w, int h) {
    std::vector<bool> full(std::size_t(std::max(h, 0)), false);
    if (w <= 0 || h <= 0) return full;
    std::vector<int> cover(std::size_t(h), 0);
    static thread_local std::vector<std::uint8_t> dots;  // (kept: no picture-sized allocation every field)
    dots.assign(std::size_t(w) * std::size_t(h), 0);
    for (const auto& b : boxes)
        for (int y = std::max(b[1], 0); y <= std::min(b[3], h - 1); ++y)
            for (int x = std::max(b[0], 0); x <= std::min(b[2], w - 1); ++x) {
                std::uint8_t& d = dots[std::size_t(y) * std::size_t(w) + std::size_t(x)];
                if (!d) d = 1, ++cover[std::size_t(y)];
            }
    for (int y = 0; y < h; ++y) full[std::size_t(y)] = cover[std::size_t(y)] >= w;
    return full;
}

void hud_scan(const gfx::Vdp2View& vdp2, int w, int h, HudScan& out) {
    out.w = w, out.h = h;
    wide_hud_cells(vdp2.regs, vdp2.vram, vdp2_hud_layers(vdp2.regs), w, h, out.boxes);
    out.full = full_rows(out.boxes, w, h);
}

void letterbox_rows(const gfx::Vdp2View& vdp2, int w, int h, int& top, int& bottom) {
    HudScan scan;
    hud_scan(vdp2, w, h, scan);
    letterbox_rows(scan, top, bottom);
}

void letterbox_rows(const HudScan& scan, int& top, int& bottom) {
    top = bottom = 0;
    const int h = scan.h;
    const std::vector<bool>& full = scan.full;
    if (int(full.size()) != h) return;
    while (top < h && full[std::size_t(top)]) ++top;
    while (bottom < h - top && full[std::size_t(h - 1 - bottom)]) ++bottom;
    if (4 * top > h || 4 * bottom > h) top = bottom = 0;  // (not bands: a covered screen)
}

namespace {

// A captured polygon as the modern renderer draws it (Stratos's fill_poly): its command's words, its camera corners
// in units (16.16 / 65536), the game's focal length (0xa0: x = 160 X / Z, y = -160 Y / Z) and near depth; false unless
// it is a distorted sprite or a polygon. A gouraud command's colours come from its table in the shown VRAM.
bool fill_poly(const game::wide::Polygon& p, const std::uint8_t* vram, gfx::Vdp1Poly3D& g) {
    const auto& b = p.command.b;
    const auto w = [&b](int off) { return std::uint32_t(b[std::size_t(off)] << 8 | b[std::size_t(off + 1)]); };
    const std::uint32_t ctrl = w(0);
    const int cmd = int(ctrl & 0xf);
    if (cmd != 2 && cmd != 4) return false;
    g = {};
    g.kind = cmd == 2 ? 0 : 1;
    g.pmod = w(4), g.colr = w(6), g.srca = w(8) * 8;
    const std::uint32_t size = w(10);
    g.tex_w = ((size >> 8) & 0x3f) * 8, g.tex_h = size & 0xff;
    g.flip = (ctrl >> 4) & 3;
    const std::uint32_t grda = w(0x1c) * 8;
    if ((g.pmod & 7) == 4 && grda != 0 && grda + 8 <= 0x80000) {
        g.gouraud_on = 1;
        for (std::uint32_t i = 0; i < 4; ++i)
            g.gouraud[i] = std::uint32_t(vram[grda + 2 * i] << 8 | vram[grda + 2 * i + 1]) & 0x7fffu;
    }
    for (int k = 0; k < 4; ++k)
        for (int c = 0; c < 3; ++c) g.corner[k][c] = float(p.corners.c[k][c]) / 65536.0f;
    g.focal = 160.0f;
    g.near_plane = float(std::max(p.corners.near_depth, 1)) / 65536.0f;
    g.anchor = p.anchor;
    g.order = p.order;
    g.disc[0] = p.disc[0], g.disc[1] = p.disc[1];  // (round wheels: a wheel's side cut to a circle)
    // A car's part (wide.h Polygon::car): against another car part, depth decides (vdp1m.hlsl kCarWindow).
    g.corner[2][3] = p.car ? 1.0f : 0.0f;
    return true;
}

}  // namespace

bool build_wide(const std::uint8_t* vram, const gfx::Vdp2View& vdp2, int width, int height, int margin, int hud,
                bool modern, gfx::Vdp1Wide& out, const HudScan* scan) {
    // The sealed frame whose 3D commands are the shown list's (the VDP1 shows a list a field or two after its build).
    const game::wide::Frame* frame = nullptr;
    const auto& frames = game::wide::sealed();
    for (auto it = frames.rbegin(); it != frames.rend(); ++it) {
        const std::uint32_t at = it->table + 0x20;
        if (it->count == 0 || at + it->scene.size() > 0x80000) continue;
        if (std::memcmp(vram + at, it->scene.data(), it->scene.size()) == 0) {
            frame = &*it;
            break;
        }
    }
    if (!frame || frame->count < 20) return false;  // a 2D screen (or nothing matched): shown 4:3
    // Afresh, but the 3D polygons' storage is kept (thousands of them in a race: no regrowth every field; Stratos's
    // performance survey, 2026-12-13).
    std::vector<gfx::Vdp1Poly3D> keep = std::move(out.polys);
    keep.clear();
    out = {};
    out.polys = std::move(keep);
    static std::uint64_t serial = 0;
    out.serial = ++serial;  // each build its own (the HUD's cells may change with the same list), as Stratos's
    out.width = width;
    out.margin = margin;
    out.hud = hud;
    out.vdp2_hud_layers = vdp2_hud_layers(vdp2.regs);
    // (the caller's scan of the same view and size when given: not made again)
    HudScan own;
    if (!scan || scan->w != width || scan->h != height) {
        hud_scan(vdp2, width, height, own);
        scan = &own;
    }
    out.hud_boxes = scan->boxes;
    // A screen whose front layers cover more than half its dot rows from edge to edge is a 2D screen with a 3D piece
    // (the title's waving flag over its bands): shown 4:3 (the kit anchors a full-width piece by stretching it). The
    // race's HUD and the rankings over the demos cover only the letterbox rows (0-7, 208-223) so.
    const std::vector<bool>& full = scan->full;
    if (2 * std::count(full.begin(), full.end(), true) > height) {
        out = {};
        return false;
    }
    if (hud != 0) out.hud_boxes.clear();
    for (std::uint32_t i = 0; i < frame->count; ++i) out.scene.push_back(frame->table + 32 * (1 + i));
    // The modern renderer: the scene's polygons as float triangles with depth (the side records among them), not walked.
    if (modern && frame->modern_ok) {
        out.modern = true;
        out.polys.reserve(frame->polygons.size());
        for (const auto& p : frame->polygons) {
            gfx::Vdp1Poly3D g;
            if (fill_poly(p, vram, g)) out.polys.push_back(g);
        }
        // (seal emits them in (anchor, order) already: the check spares a merge sort of 184-byte polygons a field,
        // D0005 "Steam Deck performance")
        const auto before = [](const gfx::Vdp1Poly3D& a, const gfx::Vdp1Poly3D& b) {
            return a.anchor < b.anchor || (a.anchor == b.anchor && a.order < b.order);
        };
        if (!std::is_sorted(out.polys.begin(), out.polys.end(), before))
            std::stable_sort(out.polys.begin(), out.polys.end(), before);
        return true;
    }
    const auto host = [](const game::wide::Command& c) {
        gfx::Vdp1Command cmd{};
        std::copy(c.b.begin(), c.b.end(), cmd.b);
        return cmd;
    };
    for (const auto& [addr, c] : frame->before) out.before.emplace_back(addr, host(c));
    for (const auto& [addr, c] : frame->after) out.after.emplace_back(addr, host(c));
    const auto by_address = [](const auto& a, const auto& b) { return a.first < b.first; };
    std::stable_sort(out.before.begin(), out.before.end(), by_address);
    std::stable_sort(out.after.begin(), out.after.end(), by_address);
    return true;
}

}  // namespace spe::app
