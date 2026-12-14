#include "game/wide.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string_view>
#include <tuple>

#include "game/fine.h"
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game::wide {

namespace {

struct Side {
    bool slave = false;
    std::uint32_t counter = 0;
    std::int32_t xy[8] = {};
    std::uint16_t mode = 0, word6 = 0;
    std::uint8_t flag = 0;
    std::uint16_t key16 = 0;  // the game's sort word: (-key) >> 12
    Corners corners;
};

int g_margin = 0;
bool g_modern = false;
std::vector<Side> g_pending;
// The modern capture's corners of the written records by counter (the master's from 0, the slave's from 600), and
// whether each was reported.
std::vector<Corners> g_kept[2];
std::vector<bool> g_has[2];
std::deque<Frame> g_sealed;
Frame g_spare;  // the last frame dropped from g_sealed: its vectors' storage for the next seal
std::uint64_t g_serial = 0;
bool g_said = false;
constexpr std::size_t kFramesKept = 4;

void put16(std::array<std::uint8_t, 32>& b, std::uint32_t off, std::uint16_t v) {
    b[off] = std::uint8_t(v >> 8);
    b[off + 1] = std::uint8_t(v);
}

// The command 0x06007bcc writes for a record: 0x060281b8 (a plain polygon of colour 0x8000) when its +6 word is 9,
// else 0x060280f8 (textured): the same reads of the game's tables, into host bytes.
Command command_of(const Side& s) {
    Command c;
    auto& b = c.b;
    const std::uint8_t mode4 = std::uint8_t((s.mode >> 4) & 0xf);  // the record's +4 byte
    if (s.word6 == 9) {
        put16(b, 0, 0x0004);
        put16(b, 4, 0x05c0);
        put16(b, 6, 0x8000);
    } else {
        const std::int32_t slot = std::int32_t(std::int16_t(s.word6)) + std::int32_t(std::uint32_t(s.flag) << 8 >> 2);
        const std::uint32_t tex = G<ushort>(0x060684ec + std::uint32_t(slot) * 2).get();
        const std::uint32_t entry = 0x06063f64 + tex * 8;
        const std::uint32_t mode = std::uint32_t(std::int32_t(std::int8_t(mode4)));
        put16(b, 0, std::uint16_t(G<uint>(0x06028178 + (mode & 0xc)).get()));
        put16(b, 4, G<ushort>(0x06028174 + (mode & 1) * 2).get());
        put16(b, 6, std::uint16_t(G<uint>(0x06059ffc).get() + std::uint32_t(std::int32_t(G<short>(entry + 6).get()))));
        put16(b, 8, std::uint16_t(G<uint>(entry).get()));
        put16(b, 0xa, G<ushort>(entry + 4).get());
    }
    for (std::uint32_t i = 0; i < 8; ++i) put16(b, 0xc + 2 * i, std::uint16_t(s.xy[i]));
    return c;
}

std::vector<int> g_group[2];  // by counter: the best-LOD group of a written record (-1 none)
std::vector<bool> g_part[2];  // by counter: written inside a car's draw (Polygon::car)
bool g_in_car = false;        // between car_begin and car_end

void clear_kept() {
    for (int s = 0; s < 2; ++s) {
        g_kept[s].clear();
        g_has[s].clear();
        g_group[s].clear();
        g_part[s].clear();
    }
}

// Full draw distance (set_far): the view the slave's cell walk used and the cells the walks drew this frame.
struct CourseView {
    bool valid = false;
    std::int32_t m[12] = {};  // the matrix: three rows of three, then the translation (the stack entry's +0x24)
    std::int32_t near_depth = 0;
    std::uint8_t flag = 0;
    std::uint32_t course = 0, col = 0, row = 0;
    bool skip_97 = false;
    std::int64_t eye_y = 0;  // the camera's world y (-R^T t), and +1 / -1: world y up on the screen
    std::int64_t up = 1;
};
int g_far = 0;
CourseView g_view;
std::vector<bool> g_cells_drawn(64 * 64, false);

struct P3 {
    std::int32_t x, y, z;
};
// mac.l over a row of the matrix (the writers' row_dot): the middle 32 bits of the 64-bit sum.
std::int32_t row(const std::int32_t (&m)[12], int r, const P3& v) {
    const std::uint64_t sum = std::uint64_t(std::int64_t(v.x) * m[3 * r]) + std::uint64_t(std::int64_t(v.y) * m[3 * r + 1]) +
                              std::uint64_t(std::int64_t(v.z) * m[3 * r + 2]);
    return std::int32_t(std::uint32_t(sum >> 16));
}

// The records of one list as the cached writers would draw them, as host polygons (reads only). `low` takes the lowest
// height of their corners over the camera's eye (world y, up by the matrix's sign).
void emit_list(const CourseView& v, std::uint32_t list, std::uint32_t vertices, std::int32_t count, bool short_vertices,
               std::vector<Polygon>& out, std::int64_t& low) {
    for (std::int32_t i = 0; i < count; ++i) {
        const std::uint32_t rec = list + 24u * std::uint32_t(i);
        const std::uint16_t mode = G<ushort>(rec + 12).get();
        if ((mode & 7u) > 4) continue;
        const std::uint16_t word6 = G<ushort>(rec + 14).get();
        if (v.skip_97 && word6 == 0x97) continue;
        Corners cn;
        cn.near_depth = v.near_depth;
        bool ok = true;
        P3 c[4];
        for (std::uint32_t k = 0; k < 4; ++k) {
            const std::uint32_t index = short_vertices ? std::uint32_t(G<ushort>(rec + 16 + 2 * k).get())
                                                       : std::uint32_t(std::int32_t(G<short>(rec + 16 + 2 * k).get()));
            P3 p;
            if (short_vertices) {
                const std::uint32_t a = vertices + index * 6u;
                p = {std::int32_t(std::uint32_t(std::int32_t(G<short>(a).get())) << 11),
                     std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 2).get())) << 11),
                     std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 4).get())) << 11)};
            } else {
                const std::uint32_t a = vertices + index * 12u;
                p = {G<int>(a).get(), G<int>(a + 4).get(), G<int>(a + 8).get()};
            }
            low = std::min(low, (std::int64_t(p.y) - v.eye_y) * v.up);
            c[k] = {row(v.m, 0, p) + v.m[9], row(v.m, 1, p) + v.m[10], row(v.m, 2, p) + v.m[11]};
            if (c[k].z <= v.near_depth) ok = false;
        }
        if (!ok) continue;
        if ((mode & 8) == 0) {  // the facing test: the normal (+0) rotated, against the first corner
            const P3 n0{G<int>(rec).get(), G<int>(rec + 4).get(), G<int>(rec + 8).get()};
            const P3 n{row(v.m, 0, n0), row(v.m, 1, n0), row(v.m, 2, n0)};
            const std::uint64_t dot = std::uint64_t(std::int64_t(c[0].x) * n.x) + std::uint64_t(std::int64_t(c[0].y) * n.y) +
                                      std::uint64_t(std::int64_t(c[0].z) * n.z);
            if (std::int32_t(std::uint32_t(dot >> 16)) <= 0) continue;
        }
        Side s;
        s.mode = mode;
        s.word6 = word6;
        s.flag = v.flag;
        Polygon p;
        p.command = command_of(s);
        for (std::uint32_t k = 0; k < 4; ++k) {
            p.corners.c[k][0] = c[k].x, p.corners.c[k][1] = c[k].y, p.corners.c[k][2] = c[k].z;
        }
        p.corners.near_depth = v.near_depth;
        out.push_back(p);
    }
}

// The vertex of a list record's corner `k` (world units), as emit_list reads it.
P3 list_vertex(std::uint32_t rec, std::uint32_t vertices, std::uint32_t k, bool short_vertices) {
    if (short_vertices) {
        const std::uint32_t a = vertices + std::uint32_t(G<ushort>(rec + 16 + 2 * k).get()) * 6u;
        return {std::int32_t(std::uint32_t(std::int32_t(G<short>(a).get())) << 11),
                std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 2).get())) << 11),
                std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 4).get())) << 11)};
    }
    const std::uint32_t a = vertices + std::uint32_t(std::int32_t(G<short>(rec + 16 + 2 * k).get())) * 12u;
    return {G<int>(a).get(), G<int>(a + 4).get(), G<int>(a + 8).get()};
}

// Each course cell's bounding sphere (world units), over every corner of both its lists: made once per course (the
// course's tables do not change while it is loaded) and kept while the tables stay where they were. Stratos's full
// draw distance tests its course blocks the same way (far.cpp, on_wide_screen).
struct CellSphere {
    double x = 0, y = 0, z = 0, r = -1;  // r < 0: the cell has no polygons
};
struct CourseSpheres {
    std::uint32_t key[7] = {};  // the course and its tables' addresses
    std::vector<CellSphere> cells;
};
CourseSpheres g_spheres;

const std::vector<CellSphere>& cell_spheres(std::uint32_t course, const std::uint32_t (&verts)[2],
                                            const std::uint32_t (&counts)[2], const std::uint32_t (&offs)[2],
                                            const std::uint32_t (&lists)[2], bool short_vertices) {
    const std::uint32_t key[7] = {course, verts[0], verts[1], counts[0], counts[1], lists[0], lists[1]};
    if (!g_spheres.cells.empty() && std::equal(key, key + 7, g_spheres.key)) return g_spheres.cells;
    std::copy(key, key + 7, g_spheres.key);
    g_spheres.cells.assign(64 * 64, CellSphere{});
    std::vector<P3> points;
    for (std::uint32_t cell = 0; cell < 64 * 64; ++cell) {
        points.clear();
        for (int l = 0; l < 2; ++l) {
            const std::int16_t n = G<short>(counts[l] + cell * 2).get();
            const std::uint32_t list = lists[l] + G<uint>(offs[l] + cell * 4).get();
            for (std::int32_t i = 0; i < n; ++i)
                for (std::uint32_t k = 0; k < 4; ++k)
                    points.push_back(list_vertex(list + 24u * std::uint32_t(i), verts[l], k, short_vertices));
        }
        if (points.empty()) continue;
        double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
        for (const P3& p : points) {
            const double q[3] = {double(p.x), double(p.y), double(p.z)};
            for (int a = 0; a < 3; ++a) lo[a] = std::min(lo[a], q[a]), hi[a] = std::max(hi[a], q[a]);
        }
        CellSphere& s = g_spheres.cells[cell];
        s.x = (lo[0] + hi[0]) / 2, s.y = (lo[1] + hi[1]) / 2, s.z = (lo[2] + hi[2]) / 2;
        double r2 = 0;
        for (const P3& p : points) {
            const double dx = double(p.x) - s.x, dy = double(p.y) - s.y, dz = double(p.z) - s.z;
            r2 = std::max(r2, dx * dx + dy * dy + dz * dz);
        }
        s.r = std::sqrt(r2);
    }
    return g_spheres.cells;
}

// False when no polygon of the cell can show: its sphere (in camera space) wholly behind the near depth, or wholly
// past one edge of the widened screen (x = 160 X / Z within -(176 + margin) .. 175 + margin, y = -160 Y / Z within
// -127 .. 80; 16 dots spare on every side). Every corner of such a cell is then dropped by emit_list's near test or
// projects past that one edge, so leaving the cell out changes no pixel; it saves the transform of every polygon beside
// and behind the view (the Steam Deck's CPU, D0005 "Steam Deck performance").
bool cell_in_view(const CourseView& v, const CellSphere& s) {
    double c[3];
    for (int r = 0; r < 3; ++r)
        c[r] = (double(v.m[3 * r]) * s.x + double(v.m[3 * r + 1]) * s.y + double(v.m[3 * r + 2]) * s.z) / 65536.0 +
               double(v.m[9 + r]);
    const double radius = s.r * 1.01 + 2.0 * 65536.0;  // (the matrix's 16.16 rounding, a unit's float, and more)
    if (c[2] + radius <= double(v.near_depth)) return false;
    const double tx = double(176 + g_margin + 16) / 160.0, ty = double(127 + 16) / 160.0;
    if (std::abs(c[0]) - tx * c[2] > radius * std::sqrt(1.0 + tx * tx)) return false;
    if (std::abs(c[1]) - ty * c[2] > radius * std::sqrt(1.0 + ty * ty)) return false;
    return true;
}

// The cells within g_far of the view cell the walks did not draw, both lists each, as host polygons.
// Appended to `dst`. The far cells' polygons are made in kept storage and sorted by key (their farthest depth, then
// their place), then copied once: the order a stable sort of the polygons themselves gives, without moving 104-byte
// polygons through the sort (Stratos's widescreen.cpp sorts indices the same way; D0005 "Steam Deck performance").
void far_polygons(std::vector<Polygon>& dst) {
    static std::vector<Polygon> out, cell_polys;
    static std::vector<std::pair<std::int64_t, std::uint32_t>> order;
    out.clear();
    const CourseView& v = g_view;
    if (!v.valid || g_far <= 0 || v.course > 2) return;
    const std::uint32_t k = v.course;
    const std::uint32_t verts[2] = {G<uint>(0x06062248 + 8 * k).get(), G<uint>(0x06062248 + 8 * k + 4).get()};
    const std::uint32_t tbl = 0x06062260 + 16 * k;
    const std::uint32_t counts[2] = {G<uint>(tbl).get(), G<uint>(tbl + 8).get()};
    const std::uint32_t offs[2] = {G<uint>(tbl + 4).get(), G<uint>(tbl + 12).get()};
    const std::uint32_t lists[2] = {G<uint>(0x06062230 + 8 * k).get(), G<uint>(0x06062230 + 8 * k + 4).get()};
    const bool short_vertices = k == 2;  // (the slave's cached writers: 0x0602b9e0 for course 2, else 0x0602abb8)
    const std::vector<CellSphere>& spheres = cell_spheres(k, verts, counts, offs, lists, short_vertices);
    const int r0 = std::max(0, int(v.row) - g_far), r1 = std::min(63, int(v.row) + g_far);
    const int c0 = std::max(0, int(v.col) - g_far), c1 = std::min(63, int(v.col) + g_far);
    for (int r = r0; r <= r1; ++r)
        for (int c = c0; c <= c1; ++c) {
            const std::uint32_t cell = std::uint32_t(r * 64 + c);
            if (g_cells_drawn[cell]) continue;
            if (spheres[cell].r < 0 || !cell_in_view(v, spheres[cell])) continue;
            cell_polys.clear();
            std::int64_t low = INT64_MAX;
            for (int l = 0; l < 2; ++l) {
                const std::int16_t n = G<short>(counts[l] + cell * 2).get();
                if (n <= 0) continue;
                emit_list(v, lists[l] + G<uint>(offs[l] + cell * 4).get(), verts[l], n, short_vertices, cell_polys, low);
            }
            // The backdrop rule (LESSONS 3.7), course 2 only (its mesa tops and ledges are slabs modelled without
            // walls): the game's window (5 cells round the view, its cone's reach) is made to be seen; a cell past it
            // that does not reach down to the eye's height would float in the sky, and is left to the backdrop. On
            // the other courses such a cell is a hill's far side or the road climbing ahead: kept (no pop-in).
            const bool in_window = std::abs(r - int(v.row)) <= 5 && std::abs(c - int(v.col)) <= 5;
            if (k == 2 && !in_window && low > 0) continue;
            out.insert(out.end(), cell_polys.begin(), cell_polys.end());
        }
    // Drawn far to near (equal depths keep this order under the depth test).
    order.clear();
    for (std::size_t i = 0; i < out.size(); ++i) {
        const Polygon& p = out[i];
        const std::int32_t far =
            std::max(std::max(p.corners.c[0][2], p.corners.c[1][2]), std::max(p.corners.c[2][2], p.corners.c[3][2]));
        order.push_back({-std::int64_t(far), std::uint32_t(i)});
    }
    std::sort(order.begin(), order.end());
    dst.reserve(dst.size() + out.size());
    for (const auto& o : order) dst.push_back(out[o.second]);
}

// Best level of detail (set_best_lod): the host's near models of the cars the game drew coarser, by group.
struct CarPoly {
    Polygon polygon;
    std::uint16_t key16 = 0;  // the object projector's sort word: (-key) >> 12
};
bool g_best_lod = false;
std::vector<std::vector<CarPoly>> g_cars;  // by group (this frame)
int g_car = -1;                           // the group of the car being drawn, else -1

// A matrix copy (three rows of three, then the translation) and the library's operations on it (0x060270f2,
// 0x060271a2, 0x06027158 and the master's twins), on the host.
struct M12 {
    std::int32_t m[12];
};
std::int32_t mid64(std::int64_t s) { return std::int32_t(std::uint32_t(std::uint64_t(s) >> 16)); }
M12 read_matrix(std::uint32_t a) {
    M12 r;
    for (std::uint32_t i = 0; i < 12; ++i) r.m[i] = G<int>(a + 4 * i).get();
    return r;
}
void translate(M12& t, std::int32_t x, std::int32_t y, std::int32_t z) {
    for (int r = 0; r < 3; ++r)
        t.m[9 + r] = mid64(std::int64_t(t.m[3 * r]) * x + std::int64_t(t.m[3 * r + 1]) * y +
                           std::int64_t(t.m[3 * r + 2]) * z) +
                     t.m[9 + r];
}
void rotate_columns(M12& t, int a, int b, std::int32_t s, std::int32_t c) {
    for (int r = 0; r < 3; ++r) {
        const std::int32_t va = t.m[3 * r + a], vb = t.m[3 * r + b];
        t.m[3 * r + a] = mid64(std::int64_t(c) * va - std::int64_t(s) * vb);
        t.m[3 * r + b] = mid64(std::int64_t(s) * va + std::int64_t(c) * vb);
    }
}
std::int32_t sine(std::int32_t angle) {  // 0x06027358's first entry (angle + 8), the second at + 0x4000
    if (fine::active()) {  // (exact, as the game's own turns in the same draw: game/fine.h)
        std::int32_t s, c;
        fine::sincos(angle, s, c);
        return s;
    }
    return G<int>(0x002f2f20 + (((std::uint32_t(angle) + 8u) >> 2) & 0x3ffcu)).get();
}
void turn_y(M12& t, std::int32_t angle) { rotate_columns(t, 0, 2, -sine(angle), sine(angle + 0x4000)); }
void turn_x(M12& t, std::int32_t angle) { rotate_columns(t, 1, 2, sine(angle), sine(angle + 0x4000)); }

// A model's vertex list and record list in host form (read from the game's, or a round wheel made from them).
struct HostRec {
    std::int32_t n[3] = {};  // the facing normal (16.16)
    std::uint16_t mode = 0, word6 = 0;
    std::uint16_t idx[4] = {};
    float disc[2] = {0, 0};  // (round wheels) the side's circle cut, Polygon::disc
};
struct HostModel {
    std::vector<P3> v;
    std::vector<HostRec> r;
};

HostModel read_model(std::uint32_t verts, std::int32_t nverts, std::uint32_t recs, std::int32_t nrecs) {
    HostModel h;
    h.v.resize(std::size_t(nverts));
    for (std::int32_t i = 0; i < nverts; ++i) {
        const std::uint32_t a = verts + 12u * std::uint32_t(i);
        h.v[std::size_t(i)] = {G<int>(a).get(), G<int>(a + 4).get(), G<int>(a + 8).get()};
    }
    h.r.resize(std::size_t(nrecs));
    for (std::int32_t i = 0; i < nrecs; ++i) {
        const std::uint32_t rec = recs + 24u * std::uint32_t(i);
        HostRec& q = h.r[std::size_t(i)];
        for (std::uint32_t k = 0; k < 3; ++k) q.n[k] = G<int>(rec + 4 * k).get();
        q.mode = G<ushort>(rec + 12).get();
        q.word6 = G<ushort>(rec + 14).get();
        for (std::uint32_t k = 0; k < 4; ++k) q.idx[k] = G<ushort>(rec + 16 + 2 * k).get();
    }
    return h;
}

// ---- Round wheels (Stratos 2026-12-12/13: "make the wheels rounder", "truly round") --------------------------------
// Daytona's wheel is a hexagonal prism about an axle along the model's X: six untextured tread quads between two X
// planes at one radius (vertices at the top and bottom, flats front and back: 0.375 and 0.325 units), an inner cap
// of two trapezoids on one plane, and on the other a textured rectangle (the hexagon's bounding box) holding the
// tyre and rim; the front pieces hold one wheel, the rear piece two. In the enhanced picture the tread is drawn with
// kRoundSides sides and the cap as a fan at the radius the side's opaque tyre texels cover (from VDP1 VRAM), and the
// side is cut per pixel to that circle (vdp1m.hlsl), so from every side the wheel is round and closed. Any other
// model, or a wheel whose texture does not cover most of the hexagon, is drawn as the game's. The game's model data
// and its records are untouched; the original picture never comes here. HORNET_WHEELS=game: the game's (developer).
constexpr int kRoundSides = 96;
constexpr double kTau = 6.283185307179586476925286766559;

bool round_wheels_on() {
    static const bool game = [] {
        const char* w = std::getenv("HORNET_WHEELS");
        return w && std::string_view(w) == "game";
    }();
    return g_modern && !game;
}

// The radius in model units of the largest circle about the axle that a side rectangle's texture covers with opaque
// texels (half a texel kept back for the bilinear fringe); negative when it is not a textured rectangle.
double side_tyre_radius(const HostRec& q, std::uint8_t flag, double half_u, double half_v) {
    if (q.word6 == 9) return -1;
    Side s;
    s.mode = q.mode, s.word6 = q.word6, s.flag = flag;
    const Command c = command_of(s);
    const auto w = [&c](int off) { return unsigned(c.b[std::size_t(off)] << 8 | c.b[std::size_t(off + 1)]); };
    const unsigned pmod = w(4), srca = w(8) * 8, size = w(10);
    const unsigned tw = ((size >> 8) & 0x3f) * 8, th = size & 0xff, mode = (pmod >> 3) & 7;
    if (tw == 0 || th == 0 || mode > 5) return -1;
    if (pmod & 0x40) return std::min(half_u, half_v);  // (SPD: every texel drawn)
    const auto& vram = sat::machine().mem.vdp1_vram;
    const auto byte = [&vram](std::size_t a) { return unsigned(vram[a % vram.size()]); };
    const double su = 2 * half_u / tw, sv = 2 * half_v / th, cu = tw / 2.0, cv = th / 2.0;
    double r = std::min(half_u, half_v);
    for (unsigned y = 0; y < th; ++y)
        for (unsigned x = 0; x < tw; ++x) {
            const std::size_t i = std::size_t(y) * tw + x;
            const unsigned code = mode <= 1   ? (byte(srca + i / 2) >> ((x & 1) ? 0 : 4)) & 15
                                  : mode <= 4 ? byte(srca + i)
                                              : byte(srca + 2 * i) << 8 | byte(srca + 2 * i + 1);
            if (code != 0) continue;
            const double du = std::max({0.0, x - cu, cu - (x + 1.0)}) * su,
                         dv = std::max({0.0, y - cv, cv - (y + 1.0)}) * sv;
            r = std::min(r, std::hypot(du, dv));
        }
    return r - 0.5 * std::max(su, sv);
}

// `h` with its wheels round; false when it holds none.
bool make_round(const HostModel& h, std::uint8_t flag, HostModel& out) {
    const auto rad = [&h](std::uint16_t i) { return std::hypot(double(h.v[i].y), double(h.v[i].z)); };
    const auto ang = [&h](std::uint16_t i) { return std::atan2(double(h.v[i].z), double(h.v[i].y)); };
    const auto x_of = [&h](std::uint16_t i) { return h.v[i].x; };
    const auto ok_idx = [&h](const HostRec& q) {
        for (const std::uint16_t i : q.idx)
            if (i >= h.v.size()) return false;
        return true;
    };
    struct Wheel {
        std::int32_t xa = 0, xb = 0;  // the tread's planes (xa < xb)
        std::vector<std::size_t> tread, caps;
        std::size_t side = ~std::size_t(0);
        double radius = 0;
    };
    std::vector<Wheel> wheels;
    for (std::size_t i = 0; i < h.r.size(); ++i) {  // tread quads: two corners on each of two X planes, one radius
        const HostRec& q = h.r[i];
        if (!ok_idx(q)) continue;
        std::int32_t lo = x_of(q.idx[0]), hi = lo;
        for (const std::uint16_t k : q.idx) lo = std::min(lo, x_of(k)), hi = std::max(hi, x_of(k));
        int at_lo = 0, at_hi = 0;
        double rmin = 1e30, rmax = 0;
        for (const std::uint16_t k : q.idx) {
            at_lo += x_of(k) == lo, at_hi += x_of(k) == hi;
            rmin = std::min(rmin, rad(k)), rmax = std::max(rmax, rad(k));
        }
        if (lo == hi || at_lo != 2 || at_hi != 2 || rmin < 1 || rmax > rmin * 1.03) continue;
        auto it = std::find_if(wheels.begin(), wheels.end(), [&](const Wheel& w) { return w.xa == lo && w.xb == hi; });
        if (it == wheels.end()) {
            wheels.push_back({});
            it = wheels.end() - 1;
            it->xa = lo, it->xb = hi;
        }
        it->tread.push_back(i);
    }
    bool any = false;
    for (Wheel& w : wheels) {
        if (w.tread.size() != 6) continue;
        double sum = 0;
        for (const std::size_t t : w.tread)
            for (const std::uint16_t k : h.r[t].idx) sum += rad(k);
        w.radius = sum / 24;
        int sides = 0;
        for (std::size_t i = 0; i < h.r.size(); ++i) {
            const HostRec& q = h.r[i];
            if (!ok_idx(q)) continue;
            const std::int32_t x = x_of(q.idx[0]);
            bool flat = x == w.xa || x == w.xb;
            double rmin = 1e30, rmax = 0, sy = 0, sz = 0;
            for (const std::uint16_t k : q.idx) {
                flat = flat && x_of(k) == x;
                rmin = std::min(rmin, rad(k)), rmax = std::max(rmax, rad(k));
                sy += h.v[k].y, sz += h.v[k].z;
            }
            if (!flat) continue;
            if (rmin > w.radius * 0.97 && rmax < w.radius * 1.03) w.caps.push_back(i);
            else if (rmin > w.radius * 1.1 && std::fabs(sy) < w.radius * 0.1 && std::fabs(sz) < w.radius * 0.1)
                w.side = i, ++sides;
        }
        if (w.caps.size() != 2 || sides != 1) continue;
        const HostRec& side = h.r[w.side];
        const auto dist = [&h](std::uint16_t a, std::uint16_t b) {
            return std::hypot(double(h.v[a].y - h.v[b].y), double(h.v[a].z - h.v[b].z));
        };
        const double half_u = dist(side.idx[0], side.idx[1]) / 2, half_v = dist(side.idx[0], side.idx[3]) / 2;
        const double tyre = side_tyre_radius(side, flag, half_u, half_v);
        if (tyre < 0.7 * w.radius) continue;  // (not the tyre texture expected: the game's wheel as it is)
        w.radius = std::min(w.radius, tyre);
        any = true;
    }
    if (!any) return false;
    out.v = h.v;
    out.r.clear();
    std::vector<int> role(h.r.size(), 0);  // 1 the wheel's first tread quad, 2 another, 3 its first cap, 4 the other
    std::vector<const Wheel*> owner(h.r.size(), nullptr);
    for (const Wheel& w : wheels) {
        if (w.side == ~std::size_t(0) || w.caps.size() != 2 || w.tread.size() != 6 || w.radius <= 0) continue;
        const HostRec& side = h.r[w.side];
        const double half_u = std::hypot(double(h.v[side.idx[0]].y - h.v[side.idx[1]].y),
                                         double(h.v[side.idx[0]].z - h.v[side.idx[1]].z)) / 2;
        const double half_v = std::hypot(double(h.v[side.idx[0]].y - h.v[side.idx[3]].y),
                                         double(h.v[side.idx[0]].z - h.v[side.idx[3]].z)) / 2;
        if (side_tyre_radius(side, flag, half_u, half_v) < 0.7 * w.radius) continue;  // (left out above)
        for (const std::size_t t : w.tread) role[t] = 2, owner[t] = &w;
        role[w.tread[0]] = 1;
        role[w.caps[0]] = 3, role[w.caps[1]] = 4;
        owner[w.caps[0]] = owner[w.caps[1]] = &w;
        owner[w.side] = &w;
    }
    for (std::size_t i = 0; i < h.r.size(); ++i) {
        const HostRec& q = h.r[i];
        const Wheel* w = owner[i];
        if (!w) {
            out.r.push_back(q);
            continue;
        }
        if (role[i] == 0) {  // the side: cut to the circle a little past the tread
            HostRec s = q;
            const double half_u = std::hypot(double(h.v[q.idx[0]].y - h.v[q.idx[1]].y),
                                             double(h.v[q.idx[0]].z - h.v[q.idx[1]].z)) / 2;
            const double half_v = std::hypot(double(h.v[q.idx[0]].y - h.v[q.idx[3]].y),
                                             double(h.v[q.idx[0]].z - h.v[q.idx[3]].z)) / 2;
            s.disc[0] = float(w->radius * 1.004 / half_u), s.disc[1] = float(w->radius * 1.004 / half_v);
            out.r.push_back(s);
            continue;
        }
        if (role[i] == 2 || role[i] == 4) continue;
        // The ring's vertices (both planes) from the first tread quad's first angle, counterclockwise in (Y, Z).
        const HostRec& p0 = h.r[w->tread[0]];
        double a_lo = ang(p0.idx[0]);
        for (const std::uint16_t k : p0.idx)
            if (std::remainder(ang(k) - a_lo, kTau) < -0.1) a_lo = ang(k);
        const std::size_t base = out.v.size();
        for (int s = 0; s < kRoundSides; ++s) {
            const double a = a_lo + kTau * s / kRoundSides;
            for (int side = 0; side < 2; ++side)
                out.v.push_back({side ? w->xb : w->xa, std::int32_t(std::lround(w->radius * std::cos(a))),
                                 std::int32_t(std::lround(w->radius * std::sin(a)))});
        }
        const auto ring = [&](int s, int side) {
            return std::uint16_t(base + std::size_t((s % kRoundSides + kRoundSides) % kRoundSides) * 2 + std::size_t(side));
        };
        if (role[i] == 1) {  // the tread: the first quad's corner pattern round the ring, its normal's sense kept
            int on_hi[4], second[4];
            for (int k = 0; k < 4; ++k) {
                on_hi[k] = x_of(p0.idx[k]) == w->xb ? 1 : 0;
                second[k] = std::fabs(std::remainder(ang(p0.idx[k]) - a_lo, kTau)) > 0.01 ? 1 : 0;
            }
            const double mid0 = a_lo + kTau / 12;
            const double sense = p0.n[1] * std::cos(mid0) + p0.n[2] * std::sin(mid0) < 0 ? -1.0 : 1.0;
            for (int s = 0; s < kRoundSides; ++s) {
                HostRec t = p0;
                for (int k = 0; k < 4; ++k) t.idx[k] = ring(s + second[k], on_hi[k]);
                const double mid = a_lo + kTau * (s + 0.5) / kRoundSides;
                t.n[0] = 0;
                t.n[1] = std::int32_t(std::lround(sense * 65536 * std::cos(mid)));
                t.n[2] = std::int32_t(std::lround(sense * 65536 * std::sin(mid)));
                out.r.push_back(t);
            }
        } else {  // role 3: the cap, a fan about the axle on its plane, turning the way the game's turns
            const int side = x_of(q.idx[0]) == w->xb ? 1 : 0;
            const int dir = std::remainder(ang(q.idx[1]) - ang(q.idx[0]), kTau) >= 0 ? 1 : -1;
            const std::uint16_t centre = std::uint16_t(out.v.size());
            out.v.push_back({side ? w->xb : w->xa, 0, 0});
            for (int j = 0; j < kRoundSides / 2; ++j) {
                HostRec c = q;
                const int s0 = dir > 0 ? 2 * j : -2 * j;
                c.idx[0] = ring(s0, side), c.idx[1] = ring(s0 + dir, side), c.idx[2] = ring(s0 + 2 * dir, side);
                c.idx[3] = centre;
                out.r.push_back(c);
            }
        }
    }
    return out.v.size() < 0x10000;
}

// The round version of a piece's model, by its content and flag (the texture's slot); null when it holds no wheel.
// read_model, kept: a car's models are read once and used while their bytes in RAM stay as they were (one memcmp of
// each, against the bytes they were read from), not read again through the accessors for every car every field (the
// best level of detail's cost on the Steam Deck's CPU, D0005 "Steam Deck performance"; Stratos keeps its host models
// the same way, far.cpp model_of).
const HostModel& cached_model(std::uint32_t verts, std::int32_t nverts, std::uint32_t recs, std::int32_t nrecs) {
    struct Entry {
        std::uint32_t verts, recs;
        std::int32_t nverts, nrecs;
        std::vector<std::uint8_t> vbytes, rbytes;  // (empty: not in plain RAM, read every time)
        HostModel model;
    };
    static std::vector<std::unique_ptr<Entry>> cache;
    const std::uint32_t vlen = 12u * std::uint32_t(nverts), rlen = 24u * std::uint32_t(nrecs);
    const std::uint8_t* vp = mem().host(verts, vlen);
    const std::uint8_t* rp = mem().host(recs, rlen);
    for (const auto& e : cache)
        if (e->verts == verts && e->recs == recs && e->nverts == nverts && e->nrecs == nrecs) {
            if (vp && rp && !e->vbytes.empty() && std::memcmp(vp, e->vbytes.data(), vlen) == 0 &&
                std::memcmp(rp, e->rbytes.data(), rlen) == 0)
                return e->model;
            e->model = read_model(verts, nverts, recs, nrecs);
            e->vbytes.clear(), e->rbytes.clear();
            if (vp && rp) e->vbytes.assign(vp, vp + vlen), e->rbytes.assign(rp, rp + rlen);
            return e->model;
        }
    if (cache.size() >= 64) cache.erase(cache.begin());
    auto e = std::make_unique<Entry>();
    e->verts = verts, e->recs = recs, e->nverts = nverts, e->nrecs = nrecs;
    e->model = read_model(verts, nverts, recs, nrecs);
    if (vp && rp) e->vbytes.assign(vp, vp + vlen), e->rbytes.assign(rp, rp + rlen);
    cache.push_back(std::move(e));
    return cache.back()->model;
}

const HostModel* round_model(const HostModel& h, std::uint32_t verts, std::uint8_t flag) {
    struct Entry {
        std::uint32_t verts;
        std::uint8_t flag;
        std::uint64_t hash;
        bool round;
        HostModel model;
    };
    static std::vector<Entry> cache;
    std::uint64_t hash = 1469598103934665603ull;
    const auto mix = [&hash](std::int64_t v) { hash = (hash ^ std::uint64_t(v)) * 1099511628211ull; };
    for (const P3& p : h.v) mix(p.x), mix(p.y), mix(p.z);
    for (const HostRec& q : h.r) {
        mix(q.n[0]), mix(q.n[1]), mix(q.n[2]), mix(q.mode), mix(q.word6);
        for (const std::uint16_t k : q.idx) mix(k);
    }
    for (const Entry& e : cache)
        if (e.verts == verts && e.flag == flag && e.hash == hash) return e.round ? &e.model : nullptr;
    if (cache.size() > 256) cache.clear();
    Entry e{verts, flag, hash, false, {}};
    e.round = make_round(h, flag, e.model);
    cache.push_back(std::move(e));
    return cache.back().round ? &cache.back().model : nullptr;
}

// A host model as the object projector would draw it under `t`, into `out`.
void emit_host(const M12& t, const HostModel& h, std::uint8_t flag, std::vector<CarPoly>& out) {
    const std::size_t nverts = h.v.size();
    std::vector<P3> cam(nverts);
    for (std::size_t i = 0; i < nverts; ++i) {
        const std::int32_t v[3] = {h.v[i].x, h.v[i].y, h.v[i].z};
        std::int32_t c[3];
        for (int r = 0; r < 3; ++r)
            c[r] = mid64(std::int64_t(v[0]) * t.m[3 * r] + std::int64_t(v[1]) * t.m[3 * r + 1] +
                         std::int64_t(v[2]) * t.m[3 * r + 2]) +
                   t.m[9 + r];
        cam[i] = {c[0], c[1], c[2]};
    }
    for (const HostRec& rec : h.r) {
        const std::uint16_t mode = rec.mode;
        if ((mode & 7u) > 4) continue;
        P3 c[4];
        bool ok = true;
        for (std::uint32_t k = 0; k < 4 && ok; ++k) {
            const std::uint32_t index = rec.idx[k];
            if (index >= nverts) ok = false;
            else c[k] = cam[index];
            if (ok && c[k].z <= 0) ok = false;
        }
        if (!ok) continue;
        if ((mode & 8) == 0) {  // 0x06031df4's facing test: the normal rotated (no translation), against corner A
            std::int32_t n[3];
            for (int r = 0; r < 3; ++r) {
                std::uint64_t sum = 0;
                for (int k = 0; k < 3; ++k) sum += std::uint64_t(std::int64_t(rec.n[k]) * t.m[3 * r + k]);
                n[r] = mid64(std::int64_t(sum));
            }
            const std::uint64_t dot = std::uint64_t(std::int64_t(c[0].x) * n[0]) + std::uint64_t(std::int64_t(c[0].y) * n[1]) +
                                      std::uint64_t(std::int64_t(c[0].z) * n[2]);
            if (mid64(std::int64_t(dot)) <= 0) continue;
        }
        const std::int32_t lo = std::min(std::min(c[0].z, c[1].z), std::min(c[2].z, c[3].z));
        const std::int32_t hi = std::max(std::max(c[0].z, c[1].z), std::max(c[2].z, c[3].z));
        std::uint32_t key = 0;
        switch (mode & 7u) {
        case 0: key = (std::uint32_t(c[0].z) + std::uint32_t(c[1].z) + std::uint32_t(c[2].z) + std::uint32_t(c[3].z)) >> 2; break;
        case 1: key = std::uint32_t(lo); break;
        case 2: key = std::uint32_t(hi); break;
        case 3: key = std::uint32_t(hi) + 0x00200000u; break;
        default: key = std::uint32_t(hi) + 0x00400000u; break;
        }
        Side s;
        s.mode = mode;
        s.word6 = rec.word6;
        s.flag = flag;
        CarPoly p;
        p.polygon.command = command_of(s);
        for (std::uint32_t k = 0; k < 4; ++k)
            p.polygon.corners.c[k][0] = c[k].x, p.polygon.corners.c[k][1] = c[k].y, p.polygon.corners.c[k][2] = c[k].z;
        p.polygon.corners.near_depth = 1;
        p.polygon.disc[0] = rec.disc[0], p.polygon.disc[1] = rec.disc[1];
        p.polygon.car = true;
        p.key16 = std::uint16_t((0u - key) >> 12);
        out.push_back(p);
    }
}

// A model (its vertex list and record list) as the object projector would draw it under `t`, into `out` (reads
// only); `wheel`: a piece of 0x0600ac44, drawn with round wheels when it holds them.
// A car's polygons by their sort word, ties in emitted order (a stable sort), sorting (word, index) pairs and moving
// each polygon once (D0005 "Steam Deck performance").
void sort_car_polys(std::vector<CarPoly>& polys) {
    static std::vector<std::uint32_t> keys;
    static std::vector<CarPoly> scratch;
    keys.clear();
    for (std::size_t i = 0; i < polys.size(); ++i) keys.push_back(std::uint32_t(polys[i].key16) << 16 | std::uint32_t(i));
    if (polys.size() >= 0x10000) {  // (more than the index's 16 bits: the plain stable sort)
        std::stable_sort(polys.begin(), polys.end(), [](const CarPoly& a, const CarPoly& b) { return a.key16 < b.key16; });
        return;
    }
    if (std::is_sorted(keys.begin(), keys.end())) return;
    std::sort(keys.begin(), keys.end());
    scratch.clear();
    scratch.reserve(polys.size());
    for (const std::uint32_t k : keys) scratch.push_back(polys[k & 0xffffu]);
    polys.swap(scratch);
}

void emit_model(const M12& t, std::uint32_t verts, std::int32_t nverts, std::uint32_t recs, std::int32_t nrecs,
                std::uint8_t flag, std::vector<CarPoly>& out, bool wheel = false) {
    if (nverts <= 0 || nrecs <= 0 || nverts > 4096) return;
    const HostModel& h = cached_model(verts, nverts, recs, nrecs);
    const HostModel* r = wheel && round_wheels_on() ? round_model(h, verts, flag) : nullptr;
    emit_host(t, r ? *r : h, flag, out);
}

// The near model set of a car (0x0600b914's 0x80 branch) under its posed matrix `t`.
std::vector<CarPoly> near_car(const M12& t, std::uint32_t obj) {
    std::vector<CarPoly> out;
    const std::uint32_t kind = G<byte>(0x06047fc4 + (obj - 0x06078900u) / 0x268u).get();
    const std::uint8_t flag = std::uint8_t(G<ushort>(0x06089e44 + 2 * kind).get());
    if (G<int>(obj + 0x1bc).get() < 1)
        emit_model(t, G<uint>(0x06062154).get(), G<int>(0x06062200).get(), G<uint>(0x06062100).get(),
                   G<int>(0x060621a8).get(), std::uint8_t(G<ushort>(0x06089e48).get()), out);
    // 0x0600ac44 (part 1): three pieces, each on a copy of the car's matrix.
    const std::uint32_t pt = 0x0605a1d5u + 4u;
    const std::uint8_t part_flag = std::uint8_t(G<ushort>(0x06089e44 + 2 * G<byte>(pt + 3).get()).get());
    const std::int32_t turn = std::int32_t(std::uint32_t(G<int>(obj + 0x40).get()) << 1);
    const auto piece = [&](std::uint32_t vec, bool turned, std::int32_t tilt, std::uint32_t kind_byte) {
        M12 p = t;
        translate(p, G<int>(vec).get(), G<int>(vec + 4).get(), std::int32_t(0u - G<uint>(vec + 8).get()));
        if (turned) turn_y(p, turn);
        turn_x(p, tilt);
        const std::uint32_t k = G<byte>(kind_byte).get();
        emit_model(p, G<uint>(0x0606212c + 4 * k).get(), G<int>(0x060621d8 + 4 * k).get(), G<uint>(0x060620d8 + 4 * k).get(),
                   G<int>(0x06062180 + 4 * k).get(), part_flag, out, true);
    };
    piece(0x06044640, true, -G<int>(obj + 0x48).get(), pt);
    piece(0x0604464c, true, -G<int>(obj + 0x48).get(), pt + 1);
    piece(0x06044670, false, -G<int>(obj + 0x50).get(), pt + 2);
    emit_model(t, G<uint>(0x06062144).get(), G<int>(0x060621f0).get(), G<uint>(0x060620f0).get(),
               G<int>(0x06062198).get(), flag, out);
    sort_car_polys(out);
    return out;
}

}  // namespace

namespace {

// The far model set of a car (0x0600b914's 0x20 branch) under `t`.
std::vector<CarPoly> far_car(const M12& t, std::uint32_t obj) {
    std::vector<CarPoly> out;
    const std::uint32_t kind = G<byte>(0x06047fc4 + (obj - 0x06078900u) / 0x268u).get();
    emit_model(t, G<uint>(0x0606215c).get(), G<int>(0x06062208).get(), G<uint>(0x06062108).get(),
               G<int>(0x060621b0).get(), std::uint8_t(G<ushort>(0x06089e44 + 2 * kind).get()), out);
    sort_car_polys(out);
    return out;
}

// The cars the game left out (cars_frame), by slot: this field's and the last one's.
std::array<bool, 40> g_culled{}, g_culled_last{};
M12 g_camera{};
bool g_camera_ok = false;

// 0x06027ede's face search, reads only: the height of the collision face under (x, z), false when there is none.
bool course_height(std::uint32_t obj, std::int32_t x, std::int32_t z, std::int32_t& y) {
    const std::uint32_t cell = ((0x03ffffffu - std::uint32_t(z)) >> 21) * 0x40 + ((std::uint32_t(x) + 0x04000000u) >> 21);
    std::int32_t count = 0;
    std::uint32_t index = 0;
    bool special = false;
    if (G<uint>(0x0607ead8).get() == 2 && G<int>(obj + 0x1ec).get() <= 70) {
        int k = 0;
        for (std::uint32_t p = 0x06061270;; p += 2, k += 2) {
            const int c = G<short>(p).get();
            if (c == 0) break;
            if (std::uint32_t(c) == cell) {
                count = G<short>(0x06061242 + std::uint32_t(k) * 2).get();
                index = std::uint32_t(std::int32_t(G<short>(0x06061240 + std::uint32_t(k) * 2).get())) >> 1;
                special = count != 0;
                break;
            }
        }
    }
    if (!special) {
        count = G<short>(0x060c2000 + cell * 4 + 2).get();
        index = std::uint32_t(std::int32_t(G<short>(0x060c2000 + cell * 4).get())) >> 1;
    }
    auto mul = [](std::int32_t a, std::int32_t b) { return std::int32_t(std::int64_t(a) * std::int64_t(b) >> 16); };
    for (std::int32_t n = 0; n < count; ++n, ++index) {
        const std::uint32_t face = 0x060a6000 + std::uint32_t(G<ushort>(0x060bf000 + index * 2).get()) * 0x34;
        const std::uint32_t flags = G<uint>(face).get();
        bool inside = true;
        for (std::uint32_t plane = 0; plane < 4 && inside; ++plane) {
            std::int32_t v = mul(G<int>(face + 0x10 + plane * 8).get(), x) + G<int>(face + 0x14 + plane * 8).get();
            if ((flags & (0x01000000u << plane)) == 0) v += z;
            if ((flags & (0x100u << plane)) != 0) v = -v;
            if (v < 0) inside = false;
        }
        if (inside) {
            y = mul(G<int>(face + 4).get(), x) + mul(G<int>(face + 8).get(), z) + G<int>(face + 0xc).get();
            return true;
        }
    }
    return false;
}

// The drawn road's height under (x, z): the course's record lists of the cell (the polygons the walks draw; the
// cells round it when its own have none there), each four-cornered record that covers the point in plan as its two
// pairs of triangles, averaged (a twisted record's middle). Of several (a line on the road, a bridge over it) the one
// nearest `near`, within 1.5 units of it. Reads only.
bool road_height(std::int32_t x, std::int32_t z, std::int32_t near, std::int32_t& y) {
    const std::uint32_t k = G<uint>(0x0607ead8).get();
    if (k > 2) return false;
    const std::uint32_t verts[2] = {G<uint>(0x06062248 + 8 * k).get(), G<uint>(0x06062248 + 8 * k + 4).get()};
    const std::uint32_t tbl = 0x06062260 + 16 * k;
    const std::uint32_t counts[2] = {G<uint>(tbl).get(), G<uint>(tbl + 8).get()};
    const std::uint32_t offs[2] = {G<uint>(tbl + 4).get(), G<uint>(tbl + 12).get()};
    const std::uint32_t lists[2] = {G<uint>(0x06062230 + 8 * k).get(), G<uint>(0x06062230 + 8 * k + 4).get()};
    const bool short_vertices = k == 2;
    const double px = double(x), pz = double(z), want = double(near);
    bool found = false;
    double best = 0;
    // The height at the point of the triangle (a, b, c) when it covers it in plan.
    const auto triangle = [&](const double* a, const double* b, const double* c, double& out) {
        const double det = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
        if (std::fabs(det) < 1.0) return false;
        const double l0 = ((b[2] - c[2]) * (px - c[0]) + (c[0] - b[0]) * (pz - c[2])) / det;
        const double l1 = ((c[2] - a[2]) * (px - c[0]) + (a[0] - c[0]) * (pz - c[2])) / det;
        const double l2 = 1 - l0 - l1;
        if (l0 < -1e-6 || l1 < -1e-6 || l2 < -1e-6) return false;
        out = l0 * a[1] + l1 * b[1] + l2 * c[1];
        return true;
    };
    const auto cell_at = [&](int row, int col) {
        if (row < 0 || row > 63 || col < 0 || col > 63) return;
        const std::uint32_t cell = std::uint32_t(row * 64 + col);
        for (int l = 0; l < 2; ++l) {
            const std::int16_t n = G<short>(counts[l] + cell * 2).get();
            const std::uint32_t list = lists[l] + G<uint>(offs[l] + cell * 4).get();
            for (int i = 0; i < n; ++i) {
                const std::uint32_t rec = list + 24u * std::uint32_t(i);
                if ((G<ushort>(rec + 12).get() & 7u) > 4) continue;
                double c[4][3];
                double lo_x = 1e18, hi_x = -1e18, lo_z = 1e18, hi_z = -1e18;
                for (std::uint32_t q = 0; q < 4; ++q) {
                    if (short_vertices) {
                        const std::uint32_t a = verts[l] + std::uint32_t(G<ushort>(rec + 16 + 2 * q).get()) * 6u;
                        for (std::uint32_t j = 0; j < 3; ++j)
                            c[q][j] = double(std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 2 * j).get())) << 11));
                    } else {
                        const std::uint32_t a = verts[l] + std::uint32_t(std::int32_t(G<short>(rec + 16 + 2 * q).get())) * 12u;
                        for (std::uint32_t j = 0; j < 3; ++j) c[q][j] = double(G<int>(a + 4 * j).get());
                    }
                    lo_x = std::min(lo_x, c[q][0]), hi_x = std::max(hi_x, c[q][0]);
                    lo_z = std::min(lo_z, c[q][2]), hi_z = std::max(hi_z, c[q][2]);
                }
                if (px < lo_x || px > hi_x || pz < lo_z || pz > hi_z) continue;
                double sum = 0, h = 0;
                int hits = 0;
                if (triangle(c[0], c[1], c[2], h) || triangle(c[0], c[2], c[3], h)) sum += h, ++hits;
                if (triangle(c[0], c[1], c[3], h) || triangle(c[1], c[2], c[3], h)) sum += h, ++hits;
                if (hits == 0) continue;
                h = sum / hits;
                if (std::fabs(h - want) > double(0x18000)) continue;
                if (!found || std::fabs(h - want) < std::fabs(best - want)) best = h, found = true;
            }
        }
    };
    const int row = int(((0x03ffffffu - std::uint32_t(z)) >> 21) & 63), col = int(((std::uint32_t(x) + 0x04000000u) >> 21) & 63);
    cell_at(row, col);
    for (int r = row - 1; r <= row + 1 && !found; ++r)
        for (int c = col - 1; c <= col + 1 && !found; ++c)
            if (r != row || c != col) cell_at(r, c);
    if (found) y = std::int32_t(std::lround(best));
    return found;
}

// The height a course-following car is drawn at, at 60 (D0007 step 14; the owner, 2026-12-13: "cars ... jumping
// position slightly from frame to frame"). The game's height +0x14 is the collision face under the car (0x06027ede),
// and on a banked bend the collision faces are flat where the drawn road is not: along a car's line there the game's
// height climbs 0.13 units a field for 6 fields, then 0.02 for 6, where the drawn road climbs 0.11 all the way, so the
// car sat between 0.23 above and 0.35 below the road it is seen on (a quarter of its height), 5 times a second
// (equal on the flat: median 0.01). At 20 Hz with no depth test it does not show; at 60 it is every car hopping. The
// drawn height is the drawn road's under the car's origin, `base` (the game's height, or the collision face's for a
// car the game left out) when no road polygon is found there: then the last offset from the base is kept. Host side,
// drawing only: the game's +0x14 is the original's.
struct Height {
    std::uint64_t field = ~std::uint64_t(0);
    std::int32_t x = 0, z = 0, base = 0;  // what the offset was found for
    std::int32_t offset = 0;
};
std::array<Height, 40> g_height{};

std::int32_t height_on_road(std::uint32_t obj, std::int32_t base) {
    if (!rate::thirds()) return base;
    Height& h = g_height[((obj - 0x06078900u) / 0x268u) % g_height.size()];
    const std::uint64_t field = sat::machine().field;
    const std::int32_t x = G<int>(obj + 0x10).get(), z = G<int>(obj + 0x18).get();
    if (h.field == field && h.x == x && h.z == z && h.base == base) return base + h.offset;
    std::int32_t y = 0;
    if (road_height(x, z, base, y)) h.offset = y - base;
    else if (h.field == ~std::uint64_t(0) || field < h.field || field > h.field + 3) h.offset = 0;
    h.field = field, h.x = x, h.z = z, h.base = base;
    return base + h.offset;
}

// The tilt the host draws a car with (the owner, 2026-12-13: "cars don't follow a line and jump position slightly").
// The game eases a car's pitch +0x1c and roll +0x24 towards its course record's (halfwords +0xc and +0x10 of the record
// 0x0600cc38 hands to 0x0600c7d4: halved a tick) only while it draws the car; a car past its 120-unit gate keeps them
// frozen. The host's far cars were posed with the record's angles as they are: a step at every section, and a pop
// of up to some 14 degrees (the frozen or eased angles against the record's, p99) each time a car crossed the gate,
// its body swinging by its origin. The drawn tilt instead: the game's angles while the game draws the car and they
// agree; the record's, eased as the game eases (half a tick: 1 - 2^(-1/3) a field), while the host poses it; and when
// the game takes the car back, eased onto the game's angles, then the game's again. Drawing only: the game's words
// stay the original's.
struct Tilt {
    std::int32_t pitch = 0, roll = 0;
    std::uint64_t frame = 0;
    bool seen = false, synced = false;  // synced: the game's own angles, as the game drew them
};
std::array<Tilt, 40> g_tilt{};
std::uint64_t g_frame = 0;  // cars_frame's count (it runs before the frame's car draws)

std::int32_t s16(std::int32_t v) { return std::int32_t(std::int16_t(v)); }

const Tilt& drawn_tilt(std::uint32_t obj) {
    const std::uint32_t slot = (obj - 0x06078900u) / 0x268u;
    Tilt& t = g_tilt[slot % g_tilt.size()];
    if (t.seen && t.frame == g_frame) return t;
    const bool game = (G<uint>(obj).get() & 0x00e00000) != 0;
    const std::uint32_t rec = G<uint>(obj + 0x1e4).get() * 0x18 + G<uint>(obj + 0x1e0).get() + 0x18;
    const std::int32_t to_pitch = game ? s16(G<int>(obj + 0x1c).get()) : G<short>(rec + 0xc).get();
    const std::int32_t to_roll = game ? s16(G<int>(obj + 0x24).get()) : G<short>(rec + 0x10).get();
    if (!t.seen || g_frame - t.frame > 3 || (game && t.synced)) {
        t.pitch = to_pitch, t.roll = to_roll, t.synced = game;
    } else {
        constexpr double kEase = 0.2062994740;  // 1 - 2^(-1/3): half a tick, a field at a time
        const auto step = [&](std::int32_t& a, std::int32_t to) {
            const std::int32_t d = s16(to - a);
            if (std::abs(d) <= 16) return a = to, true;
            a = s16(a + std::int32_t(std::lround(double(d) * kEase)));
            return false;
        };
        const bool p = step(t.pitch, to_pitch), r = step(t.roll, to_roll);
        t.synced = game && p && r;
    }
    t.seen = true, t.frame = g_frame;
    return t;
}

// A car posed as 0x0600b914 does from the camera at height y (the car's origin, before +0x1b4), with the drawn tilt.
void pose_at(std::uint32_t obj, std::int32_t y, const Tilt& tilt, M12& t) {
    t = g_camera;
    translate(t, G<int>(obj + 0x10).get(), y + G<int>(obj + 0x1b4).get(), G<int>(obj + 0x18).get());
    turn_y(t, 0x8000 + rate::drawn_yaw(obj));  // (+0x20; at 60 smooth through corners, D0007 step 12)
    rotate_columns(t, 0, 1, sine(-tilt.roll), sine(-tilt.roll + 0x4000));
    turn_x(t, -tilt.pitch);
    if (G<int>(obj + 0x1bc).get() + G<int>(obj + 0xb8).get() != 0) {
        turn_y(t, -G<int>(obj + 0x1cc).get() - G<int>(obj + 0x1d8).get());
        const std::int32_t roll = -G<int>(obj + 0x1d0).get();
        rotate_columns(t, 0, 1, sine(roll), sine(roll + 0x4000));
        turn_x(t, -G<int>(obj + 0x1c8).get());
    }
}

// A car the game did not pose: the host's height (the collision face under it) and the drawn tilt. False when no face
// is under it.
bool pose_host(std::uint32_t obj, M12& t) {
    std::int32_t y = 0;
    if (!course_height(obj, G<int>(obj + 0x10).get(), G<int>(obj + 0x18).get(), y)) return false;
    pose_at(obj, height_on_road(obj, y), drawn_tilt(obj), t);  // (at 60 on the drawn road: height_on_road)
    return true;
}

}  // namespace

std::int32_t car_height(std::uint32_t obj) {
    const std::int32_t game = G<int>(obj + 0x14).get();
    if (!rate::thirds() || obj < 0x06078900u || (obj - 0x06078900u) / 0x268u >= g_height.size()) return game;
    return height_on_road(obj, game);
}

void set_best_lod(bool on) { g_best_lod = on; }

void cars_frame() {
    ++g_frame;
    g_culled_last = g_culled;
    g_culled.fill(false);
    g_camera_ok = false;
    if (!g_modern || g_far <= 0 || G<uint>(0x0607eae0).get() != 0) return;
    g_camera = read_matrix(G<uint>(0x06089edc).get());
    g_camera_ok = true;
    const std::uint32_t count = std::min<std::uint32_t>(G<uint>(0x0607ea98).get(), 40);
    for (std::uint32_t i = 1; i < count; ++i) {
        const std::uint32_t obj = 0x06078900u + i * 0x268u;
        if ((G<uint>(obj).get() & 0x00e00000) != 0) continue;
        g_culled[i] = true;
        M12 t;
        if (!pose_host(obj, t)) continue;
        // In view, roughly (the car's origin in camera space, 16.16; a car is some 5 units long): ahead, within the
        // widest picture's sides and the height's.
        const std::int64_t cx = t.m[9], cy = t.m[10], cz = t.m[11];
        if (cz < 0x40000) continue;
        if (std::abs(cx) > 2 * cz + 0x80000 || std::abs(cy) > 2 * cz + 0x80000) continue;
        g_cars.push_back(g_best_lod ? near_car(t, obj) : far_car(t, obj));
    }
}

void car_begin(bool slave, std::uint32_t obj, bool near_model) {
    g_car = -1;
    g_in_car = true;
    if (!g_modern || !g_best_lod || near_model) return;
    M12 t = read_matrix(G<uint>(slave ? 0x0608a52c : 0x06089edc).get());
    // A car the game left out on the last field: its step took the left-out branch (its height 0), so the game's
    // matrix is posed on the ground plane; the host's pose instead.
    const std::uint32_t slot = (obj - 0x06078900u) / 0x268u;
    if (g_camera_ok && slot < g_culled_last.size() && g_culled_last[slot]) {
        M12 h;
        if (pose_host(obj, h)) t = h;
    } else if (g_camera_ok) {
        // Back from the host's pose: the drawn tilt eases onto the game's angles before the game's matrix is used.
        const Tilt& tilt = drawn_tilt(obj);
        if (!tilt.synced) pose_at(obj, rate::drawn_height(obj), tilt, t);
    }
    g_cars.push_back(near_car(t, obj));
    g_car = int(g_cars.size()) - 1;
}

void car_end() {
    g_car = -1;
    g_in_car = false;
}

void car_parts(bool on) { g_in_car = on; }

namespace {
bool g_piece = false;  // a piece_begin group is open
}  // namespace

void piece_begin(bool slave, std::uint32_t kind, std::uint8_t flag) {
    if (g_car >= 0 || !round_wheels_on()) return;
    const std::uint32_t verts = G<uint>(0x0606212c + 4 * kind).get(), recs = G<uint>(0x060620d8 + 4 * kind).get();
    const std::int32_t nverts = G<int>(0x060621d8 + 4 * kind).get(), nrecs = G<int>(0x06062180 + 4 * kind).get();
    if (nverts <= 0 || nrecs <= 0 || nverts > 4096) return;
    const HostModel* r = round_model(cached_model(verts, nverts, recs, nrecs), verts, flag);
    if (!r) return;
    std::vector<CarPoly> polys;
    emit_host(read_matrix(G<uint>(slave ? 0x0608a52c : 0x06089edc).get()), *r, flag, polys);
    sort_car_polys(polys);
    g_cars.push_back(std::move(polys));
    g_car = int(g_cars.size()) - 1;
    g_piece = true;
}

void piece_end() {
    if (g_piece) g_car = -1;
    g_piece = false;
}

void set_far(int radius) { g_far = std::max(0, radius); }

void course_view() {
    if (!g_modern || g_far <= 0) return;
    CourseView& v = g_view;
    const std::uint32_t m = G<uint>(0x0608a52c).get();  // the slave's matrix stack: the camera
    for (std::uint32_t i = 0; i < 12; ++i) v.m[i] = G<int>(m + 4 * i).get();
    v.near_depth = G<int>(0x06063f08).get();
    v.flag = std::uint8_t(G<ushort>(0x06089e96).get());
    v.course = G<uint>(0x0607ead8).get();
    v.col = ((G<uint>(0x06063df8).get() + 0x04000000u) >> 21) & 63;
    v.row = ((0x03ffffffu - G<uint>(0x06063e00).get()) >> 21) & 63;
    v.skip_97 = v.course != 2 && G<short>(0x0605be36).get() != 0;
    // The eye in the world: -R^T t (the rows are 16.16 unit vectors); world y is up when it raises camera y.
    v.eye_y = -((std::int64_t(v.m[1]) * v.m[9] + std::int64_t(v.m[4]) * v.m[10] + std::int64_t(v.m[7]) * v.m[11]) >> 16);
    v.up = v.m[4] >= 0 ? 1 : -1;
    v.valid = true;
}

void cell_drawn(std::uint32_t cell) {
    if (g_modern && g_far > 0 && cell < g_cells_drawn.size()) g_cells_drawn[cell] = true;
}

void set_capture(int margin, bool modern) {
    g_margin = std::max(0, margin);
    g_modern = modern;
    g_pending.clear();
    clear_kept();
    g_sealed.clear();
}

int margin() { return g_margin; }
bool modern() { return g_modern; }

bool wide_on_screen(const std::int32_t (&xy)[8]) {
    const std::int32_t hx = 176 + g_margin;
    bool left = true, right = true, top = true, bottom = true;
    for (int k = 0; k < 4; ++k) {
        const std::int32_t x = xy[2 * k], y = xy[2 * k + 1];
        left = left && x < -hx;
        right = right && x >= hx;
        top = top && y < -127;
        bottom = bottom && y >= 81;
    }
    return !(left || right || top || bottom);
}

void kept(bool slave, std::uint32_t counter, const Corners& corners) {
    if (!g_modern) return;
    const int s = slave ? 1 : 0;
    const std::uint32_t i = slave ? counter - 600 : counter;
    if (i > 4096) return;  // (out of the list: never read)
    if (g_kept[s].size() <= i) {
        g_kept[s].resize(i + 1);
        g_has[s].resize(i + 1, false);
        g_group[s].resize(i + 1, -1);
        g_part[s].resize(i + 1, false);
    }
    g_kept[s][i] = corners;
    g_has[s][i] = true;
    g_part[s][i] = g_in_car;
    g_group[s][i] = g_car;  // (a car the host draws at its near model: this record is left out)
}

void dropped(bool slave, std::uint32_t counter, const std::int32_t (&xy)[8], std::uint16_t mode, std::uint16_t word6,
             std::uint8_t flag, std::uint32_t key, const Corners& corners) {
    if (g_margin == 0 || g_car >= 0 || !wide_on_screen(xy)) return;
    Side s;
    s.slave = slave;
    s.counter = counter;
    std::copy(std::begin(xy), std::end(xy), s.xy);
    s.mode = mode;
    s.word6 = word6;
    s.flag = flag;
    s.key16 = std::uint16_t((0u - key) >> 12);
    s.corners = corners;
    g_pending.push_back(s);
}

void seal(std::uint32_t slave_from) {
    if (g_margin == 0 && !g_modern) return;
    // After 0x060078dc's merge: the master's records 0 .. slave_from - 1 then the slave's (copied behind them only when
    // the master had fewer than 600), the list sorted (0x0606a4f8: indexes, ascending by the key words kept at
    // 0x060a17a8, stable), the commands built at 0x0606bdfc; the counters are not reset yet.
    constexpr std::uint32_t kList = 0x0606a4f8, kKeys = 0x060a17a8;
    const std::uint32_t n = G<uint>(0x060620d0).get();
    const bool merged = slave_from < 600;
    // A fresh frame that keeps the dropped one's vector storage (no regrowth from empty every field; Stratos's
    // performance survey, 2026-12-13); every other member starts at its default.
    Frame f;
    f.scene = std::move(g_spare.scene), f.before = std::move(g_spare.before), f.after = std::move(g_spare.after);
    f.polygons = std::move(g_spare.polygons);
    f.scene.clear(), f.before.clear(), f.after.clear(), f.polygons.clear();
    f.serial = ++g_serial;
    f.table = (G<uint>(0x06063f5c).get() - 0x25c00000u) & 0x7ffffu;
    f.count = n;
    f.scene.resize(std::size_t(n) * 32);
    // (RAM is kept in the Saturn's byte order, so one copy is the bytes G<byte> reads one at a time)
    if (const std::uint8_t* src = n > 0 ? mem().host(0x0606bdfc, 32 * n) : nullptr)
        std::memcpy(f.scene.data(), src, std::size_t(n) * 32);
    else
        for (std::uint32_t i = 0; i < n; ++i)
            for (std::uint32_t k = 0; k < 32; ++k)
                f.scene[std::size_t(i) * 32 + k] = G<byte>(0x0606bdfc + 32 * i + k).get();
    // Each side record's place: the game's order is (key word, index); a side record sits at index (its counter's
    // record) - 1/2 in that numbering, so before the game record its writer emitted next.
    struct Placed {
        std::uint16_t key;
        std::uint64_t pos;  // 2 * index (+1 for a side record: after the record before it)
        const Side* side;
    };
    std::vector<Placed> sides;
    for (const Side& s : g_pending) {
        std::uint64_t index;
        if (!s.slave) index = s.counter;
        else {
            if (!merged) continue;  // (the slave's records were not merged: neither are its sides)
            index = std::uint64_t(slave_from) + (s.counter - 600);
        }
        sides.push_back({s.key16, 2 * index, &s});  // before record `index`: 2 * index - 1 < 2 * index
    }
    std::stable_sort(sides.begin(), sides.end(), [](const Placed& a, const Placed& b) {
        return std::tie(a.key, a.pos) < std::tie(b.key, b.pos);
    });
    // The modern capture: every written record's corners, by its merged index (the self-check: all n reported).
    std::vector<const Corners*> by_index(n, nullptr);
    std::vector<int> group_of(n, -1);  // best LOD: the car group a record belongs to
    std::vector<bool> part_of(n, false);  // a car's part (Polygon::car)
    if (g_modern) {
        f.modern_ok = true;
        for (std::uint32_t i = 0; i < n; ++i) {
            const bool slave = i >= slave_from;
            const std::uint32_t c = slave ? i - slave_from : i;
            const int s = slave ? 1 : 0;
            if ((slave && !merged) || c >= g_has[s].size() || !g_has[s][c]) {
                f.modern_ok = false;
                if (!g_said) {
                    std::fprintf(stderr, "wide: record %u of %u written without its corners (modern off for the "
                                         "frame)\n", i, n);
                    g_said = true;
                }
                break;
            }
            by_index[i] = &g_kept[s][c];
            group_of[i] = c < g_group[s].size() ? g_group[s][c] : -1;
            part_of[i] = c < g_part[s].size() && g_part[s][c];
        }
        if (f.modern_ok) f.polygons.reserve(n + sides.size());
    }
    // Best LOD: each host car polygon by its own sort word, at its car's first record's place on a tie (+1: after
    // it), as the game's per-polygon sort places a near-model car's polygons among the road's; a whole car put at
    // its first (farthest) record would let road and line polygons nearer than that cover it. A car that wrote no
    // record ties at the list's start.
    std::vector<Placed> cars;
    std::vector<const Polygon*> car_poly;  // (alongside `cars`)
    if (f.modern_ok && n > 0 && !g_cars.empty()) {
        std::vector<std::uint64_t> first(g_cars.size(), ~std::uint64_t(0));
        for (std::uint32_t idx = 0; idx < n; ++idx) {
            const int g = group_of[idx];
            if (g >= 0 && std::size_t(g) < g_cars.size()) first[std::size_t(g)] = std::min<std::uint64_t>(first[std::size_t(g)], idx);
        }
        for (std::size_t g = 0; g < g_cars.size(); ++g) {
            const std::uint64_t pos = first[g] == ~std::uint64_t(0) ? 0 : 2 * first[g] + 1;
            for (const CarPoly& cp : g_cars[g]) cars.push_back({cp.key16, pos, nullptr}), car_poly.push_back(&cp.polygon);
        }
        std::vector<std::size_t> perm(cars.size());
        for (std::size_t k = 0; k < perm.size(); ++k) perm[k] = k;
        std::stable_sort(perm.begin(), perm.end(), [&](std::size_t a, std::size_t b) {
            return std::tie(cars[a].key, cars[a].pos) < std::tie(cars[b].key, cars[b].pos);
        });
        std::vector<Placed> sorted;
        std::vector<const Polygon*> sorted_poly;
        for (const std::size_t k : perm) sorted.push_back(cars[k]), sorted_poly.push_back(car_poly[k]);
        cars = std::move(sorted);
        car_poly = std::move(sorted_poly);
    }
    // Full draw distance: the host's far cells, drawn first (at the first command's place).
    std::uint32_t order = 0;
    if (f.modern_ok && n > 0) {
        far_polygons(f.polygons);  // (into the kept storage: f.polygons is empty here)
        for (Polygon& p : f.polygons) p.anchor = f.table + 32, p.order = order++;
        f.far_count = std::uint32_t(f.polygons.size());
        f.polygons.reserve(f.polygons.size() + n + sides.size());
    }
    // Walk the game's sorted list alongside: a side goes before the first game record that sorts after it.
    std::size_t at = 0, car_at = 0;
    for (std::uint32_t i = 0; i <= n; ++i) {
        std::uint16_t key = 0;
        std::uint64_t pos = 0;
        std::uint32_t idx = 0;
        if (i < n) {
            idx = G<ushort>(kList + 2 * i).get();
            key = G<ushort>(kKeys + 2 * idx).get();
            pos = 2 * std::uint64_t(idx);
        }
        const std::uint32_t anchor = f.table + 32 * (1 + std::min(i, n > 0 ? n - 1 : 0));
        while (at < sides.size() &&
               (i == n || std::tie(sides[at].key, sides[at].pos) < std::tie(key, pos) ||
                (sides[at].key == key && sides[at].pos == pos))) {
            const Side& s = *sides[at].side;
            const Command c = command_of(s);
            if (n > 0) {
                if (i < n) f.before.emplace_back(anchor, c);
                else f.after.emplace_back(anchor, c);
                if (f.modern_ok) f.polygons.push_back({c, s.corners, anchor, order++});
            }
            ++at;
        }
        while (car_at < cars.size() &&
               (i == n || std::tie(cars[car_at].key, cars[car_at].pos) < std::tie(key, pos))) {
            Polygon p = *car_poly[car_at];
            p.anchor = anchor;
            p.order = order++;
            f.polygons.push_back(p);
            ++car_at;
        }
        const int group = i < n && idx < n ? group_of[idx] : -1;
        if (i < n && f.modern_ok && group >= 0 && std::size_t(group) < g_cars.size()) {
            // A car the host draws at its near model: the game's coarse records are left out (its polygons above).
        } else if (i < n && f.modern_ok && idx < n) {
            Polygon p;
            std::copy_n(f.scene.begin() + std::ptrdiff_t(i) * 32, 32, p.command.b.begin());
            p.corners = *by_index[idx];
            p.car = part_of[idx];
            p.anchor = anchor;
            p.order = order++;
            f.polygons.push_back(p);
        }
    }
    g_pending.clear();
    clear_kept();
    g_view.valid = false;
    std::fill(g_cells_drawn.begin(), g_cells_drawn.end(), false);
    g_cars.clear();
    g_car = -1;
    g_sealed.push_back(std::move(f));
    while (g_sealed.size() > kFramesKept) {
        g_spare = std::move(g_sealed.front());  // (its storage serves the next frame)
        g_sealed.pop_front();
    }
}

const std::deque<Frame>& sealed() { return g_sealed; }

}  // namespace spe::game::wide
