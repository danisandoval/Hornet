-- BizHawk oracle trace: one run of the original game from power-on, with optional scripted input.
-- Started by tools/oracle/run_trace.ps1 (never by hand: it pins the save RAM first). Settings arrive as
-- environment variables:
--   SPE_TRACE_OUT=local/oracle/<name>    folder, created by the caller; relative to the repo root
--   SPE_TRACE_FRAMES=3600                frames to run
--   SPE_TRACE_INPUT=local/oracle/x.inp   optional; lines "<frame> <button>[,<button>...]" (see load_input)
--   SPE_TRACE_DUMPS=300,600,1200         optional; frames whose memories are dumped
--   SPE_TRACE_SHOT_EVERY=300             optional; a screenshot every N frames (SPE_TRACE_SHOT_FROM / _TO: only there)
--   SPE_TRACE_STATE_SAVE=21250,...       optional; state_<frame>.State saved at these frames
--   SPE_TRACE_STATE_LOAD=local/oracle/x/state_21250.State  optional; start from that state, not power-on
--   SPE_TRACE_SCENE=060a001c:4,060aa807:1  optional; the game's own state words (its scene pointer, mode byte...),
--                                        work RAM-H addresses with sizes 1, 2 or 4: scenes.tsv logs each change of
--                                        them together. Find them in the main loop first (docs/NEW_PORT.md);
--                                        Sega Rally's were its main-loop scene pointer and the mode byte it dispatches on.
--   SPE_TRACE_WATCH=060a8c61:1,...       optional; watch.tsv logs each change of each value on its own
--   SPE_TRACE_INJECT=<first>-<last>:<file>[;...]  optional; memory written every frame (tools/oracle/vdp1probe.py)
--   SPE_TRACE_LIVE=<frame>               optional; from this frame on a person plays: normal speed, the window shown,
--                                        no scripted input, and the pad as the core read it each frame written to
--                                        live.inp (input-file lines, flushed as each press ends, so closing the
--                                        window keeps them; the other logs flush too)
-- Writes into the out folder (derived from the game, never committed):
--   scenes.tsv    frame, old, new: each change of the SPE_TRACE_SCENE words
--   watch.tsv     frame, address, value (hex): each change of a watched value
--   hashes.tsv    every 60 frames: frame, SHA-256 of Work RAM-H and of Work RAM-L
--   wramh_<frame>.bin / wraml_<frame>.bin at the dump frames (Saturn byte order), with vdp1_, vdp1fb_, vdp2_
--                 and cram_<frame>.bin (VDP1 RAM and framebuffer, VDP2 RAM and colour RAM) and dump_<frame>.png
--                 plus dump_<frame+1>.png screenshots
--   shot_<frame>.png  every SPE_TRACE_SHOT_EVERY frames
--   buttons.txt   the joypad button names this core accepts
--   result.txt    ok / error
-- Input is applied with joypad.set each frame, so a run is a pure function of the input file: running it twice must
-- give identical hashes (the determinism control; make it once per new game).
-- Stratos's tools/oracle/trace.lua also lines an input script up with game events (a port recording played in step
-- with the port's scenes) and logs Sega Rally's race counter and car objects: bring such parts over per game.

local root = "../../"  -- BizHawk runs scripts with their own folder (tools/oracle/) as the current directory
local function env(name, default)
    local v = os.getenv(name)
    if v == nil or v == "" then return default end
    return v
end

local out = root .. env("SPE_TRACE_OUT", "local/oracle/trace") .. "/"
local frames = tonumber(env("SPE_TRACE_FRAMES", "3600"))
local input_path = env("SPE_TRACE_INPUT", nil)
local shot_every = tonumber(env("SPE_TRACE_SHOT_EVERY", "0"))
-- Shots only inside the frames being compared (a variant's prefix was shot by the run it shares it with).
local shot_from = tonumber(env("SPE_TRACE_SHOT_FROM", "0"))
local shot_to = tonumber(env("SPE_TRACE_SHOT_TO", "0"))
-- Savestates: SPE_TRACE_STATE_SAVE=21250,... writes state_<frame>.State into the out folder at those frames;
-- SPE_TRACE_STATE_LOAD=<file> (repo-relative) starts the run from such a state instead of power-on. The state holds
-- the frame counter (input files keep their absolute frames) and the save RAM of the run that made it, so a variant
-- only replays its own frames.
local state_saves = {}
for n in string.gmatch(env("SPE_TRACE_STATE_SAVE", ""), "%d+") do state_saves[tonumber(n)] = true end
local state_load = env("SPE_TRACE_STATE_LOAD", nil)
local dumps = {}
for n in string.gmatch(env("SPE_TRACE_DUMPS", ""), "%d+") do dumps[tonumber(n)] = true end

-- Probe injection (tools/oracle/vdp1probe.py): "<first>-<last>:<file>[;...]", files relative to the repo root.
-- Every frame from first to last the file's chunks are written (after the frame, before its dumps): a 4-byte
-- big-endian address (bit 31 set: Work RAM High, else VDP1 RAM), a 4-byte length, the bytes.
local injects = {}
for a, b, path in string.gmatch(env("SPE_TRACE_INJECT", ""), "(%d+)-(%d+):([^;]+)") do
    local f = assert(io.open(root .. path, "rb"))
    local data = f:read("*a")
    f:close()
    local chunks = {}
    local p = 1
    while p + 8 <= #data do
        local b1, b2, b3, b4, l1, l2, l3, l4 = string.byte(data, p, p + 7)
        local addr = ((b1 * 256 + b2) * 256 + b3) * 256 + b4
        local len = ((l1 * 256 + l2) * 256 + l3) * 256 + l4
        local bytes = {}
        for i = 1, len do bytes[i] = string.byte(data, p + 7 + i) end
        local domain = "VDP1 Ram"
        if addr >= 0x80000000 then
            domain = "Work Ram High"
            addr = addr - 0x80000000
        end
        chunks[#chunks + 1] = {addr = addr, bytes = bytes, domain = domain}
        p = p + 8 + len
    end
    injects[#injects + 1] = {first = tonumber(a), last = tonumber(b), chunks = chunks}
end

local H, L = "Work Ram High", "Work Ram Low"
local shot_next = nil
local live_from = tonumber(env("SPE_TRACE_LIVE", "-1"))

-- The live recorder: one open range per held button; a range is written (and flushed) when the button is let go.
local live = nil
local live_pad = {}  -- the digital pad's buttons (the keyboard peripheral's keys also start with "P1 ")
for _, b in ipairs({"Up", "Down", "Left", "Right", "Start", "A", "B", "C", "X", "Y", "Z", "L", "R",
                    "AnalogMode", "DigitalMode"}) do
    live_pad["P1 " .. b] = true
end
local apply_pad              -- set in main: one frame's input-file entries to the core
local live_axes = {}         -- the 3D pad's analog inputs and their rest values (empty for the digital pad)
local live_alias = {}        -- core name -> input-file name (the 3D pad's D-pad and stick)
local function live_step(f, pad)
    for core_name, down in pairs(pad) do
        local name = live_alias[core_name] or core_name
        if down == true and live_pad[name] then
            local r = live.runs[name]
            if r and r.last == f - 1 then r.last = f else
                if r then live.write(r, name) end
                live.runs[name] = {first = f, last = f}
            end
        end
    end
    for name, r in pairs(live.runs) do
        if r.last < f then live.write(r, name); live.runs[name] = nil end
    end
    -- An analog input away from rest: one range per run of equal values ("first-last P1_StickX=v").
    for core_name, rest in pairs(live_axes) do
        local name = (live_alias[core_name] or core_name) .. "="
        local v = pad[core_name]
        local r = live.axis_runs[name]
        if r and (r.value ~= v or r.last ~= f - 1) then live.write(r, name .. r.value); r = nil end
        if v ~= rest then
            if r then r.last = f else r = {first = f, last = f, value = v} end
        end
        live.axis_runs[name] = r
    end
end
local read_h  -- below

-- Daytona USA autopilot (SPE_TRACE_AUTOPILOT="sign=1,look=3,lane=3.5,dead=0.04,scene=0605ad10"): while the scene
-- word is 0x11 (the race) it holds the accelerator (C) and steers left / right towards a point of the course-line
-- table (*0x0607eb88: 8 lane points of 16 bytes per section, x +0 and z +4) `look` sections ahead of the player's
-- section (+0x1ec of the player 0x0607e944), between lanes floor(lane) and ceil(lane). The heading is the car's
-- movement (+0x10 x, +0x18 z over 4 fields). `sign` picks which button turns which way. The presses it makes are
-- written to autopilot.inp in the input-script format (ranges), so a run can be replayed without it; autopilot.tsv
-- logs the car every 2 fields.
local autopilot = nil
do
    local spec = env("SPE_TRACE_AUTOPILOT", nil)
    if spec then
        autopilot = {sign = -1, look = 3, lane = 3.5, dead = 0.04, kd = 1.0, lift = 0.6, cl = 6, curv = 0.8,
                     vlift = 235000, vbrake = 265000, bend = 0,
                     ahead = 4000000, back = 300000, clear = 2.0, lstep = 0.05,
                     scene = 0x0605ad10, hist = {}, runs = {},
                     pit = 0, pitlap = 0, pitsec = 86, pitlane = 6.5, p0x = -8500000, p1x = -6500000, p2x = -1000000, pz = -4100000,
                     v1 = 150000, v2 = 40000, sx = -3050000}
        for k, v in spec:gmatch("(%w+)=([^,]+)") do
            if k == "scene" then autopilot.scene = tonumber(v, 16) else autopilot[k] = tonumber(v) end
        end
    end
end

local function s32(v) if v >= 0x80000000 then return v - 0x100000000 end return v end

-- The autopilot's buttons for the coming frame (a set, possibly empty) and its log line.
-- Pit stop (pit=1): from section `pitsec` of lap `pitlap` (+0x228) the car follows the course line on lane `pitlane`
-- ("line", speed v1) until x passes p0x, then leaves it for course 0's pit road (the band of road faces at z
-- -4.7M..-3.4M east of the start, sections 95-0) and stops in the pit box, the collision face with flags 0x41
-- (x -3.60M..-2.03M, z -4.72M..-3.41M; its direction halfword 0xc001, east: 0x0602d9f0 wants the heading +0x28
-- within -0x17ff..+0x800 of it, the car stopped, no wrong-way flag 8). Steps: "road" towards (p1x, pz) then (p2x, pz)
-- at speed v1 / v2 (C below, B above a 5000 band), "stop" from x > sx (B until the speed is 0), then nothing.
-- Heading: +0x28 as a signed halfword, 0 = +z, increasing to the left (Left).
local function pit_step(ap, obj, x, z, buttons)
    local yaw = read_h(obj + 0x28, 4) & 0xffff
    if yaw >= 0x8000 then yaw = yaw - 0x10000 end
    local speed = s32(read_h(obj + 0xc, 4))
    local function hold(v)
        if speed > v + 5000 then buttons["P1 B"] = true elseif speed < v - 5000 then buttons["P1 C"] = true end
    end
    local function steer(tx, tz)
        local a = yaw * math.pi / 32768
        local hx, hz = -math.sin(a), math.cos(a)
        local dx, dz = tx - x, tz - z
        local err = math.atan(hx * dz - hz * dx, hx * dx + hz * dz)
        if err > ap.dead then buttons["P1 Left"] = true elseif err < -ap.dead then buttons["P1 Right"] = true end
    end
    local st = ap.pit
    if st == "road" then
        if x < ap.p1x then steer(ap.p1x, ap.pz); hold(ap.v1)
        else steer(ap.p2x, ap.pz); hold(ap.v2) end
        if x > ap.sx then ap.pit = "stop" end
    elseif st == "stop" then
        if speed > 10000 then steer(ap.p2x, ap.pz) end
        if speed > 0 then buttons["P1 B"] = true else ap.pit = "done" end
    end
    return string.format("%s/%04x/%d", ap.pit, yaw & 0xffff, speed)
end

local function autopilot_step(f)
    local ap = autopilot
    local scene = read_h(ap.scene, 4)
    -- After the pit stop (scene 0x1d) the course line again, on the first lane.
    if scene == 0x1d and type(ap.pit) == "string" then ap.pit, ap.lane = 0, ap.lane0 end
    if scene ~= 0x11 then ap.hist = {} return {}, nil end
    local obj = read_h(0x0607e944, 4)
    local x, z = s32(read_h(obj + 0x10, 4)), s32(read_h(obj + 0x18, 4))
    local sec = s32(read_h(obj + 0x1ec, 4))
    if ap.pit and ap.pit ~= 0 then
        local lap = s32(read_h(obj + 0x228, 4))
        if ap.pit == 1 and (lap > ap.pitlap or (lap == ap.pitlap and sec >= ap.pitsec)) then
            ap.pit = "line"
            ap.lane0, ap.lane = ap.lane, ap.pitlane
        end
        -- "line": the course line on lane pitlane at speed v1 until x passes p0x, then the pit road.
        if ap.pit == "line" and x > ap.p0x then ap.pit = "road" end
        if ap.pit ~= 1 and ap.pit ~= "line" then
            local buttons = {}
            local s = pit_step(ap, obj, x, z, buttons)
            local probes = read_h(obj + 0x120, 4) & read_h(obj + 0x124, 4) & read_h(obj + 0x128, 4) &
                read_h(obj + 0x12c, 4)
            local line = string.format("%d\t%d\t%d\t%d\t%d\t%d\t%x\t%d\t%d\t%x\t%s%s%s%s@%s\n", f, sec, lap, x, z,
                s32(read_h(obj + 0xc, 4)), probes, s32(read_h(0x0607eaac, 4)), s32(read_h(0x0607ebd0, 4)),
                read_h(0x0605a1c4, 4), buttons["P1 Left"] and "L" or (buttons["P1 Right"] and "R" or "-"),
                buttons["P1 C"] and "C" or "", buttons["P1 B"] and "B" or "", "", s)
            return buttons, line
        end
    end
    local n = read_h(0x0607ea9c, 4) + 1
    local base = read_h(0x0607eb88, 4)
    local s = (sec + ap.look) % n
    -- Traffic: the computer cars (0x06078900 + i * 0x268, i = 1 .. *0x0607ea98 - 1) between `back` behind and
    -- `ahead` in front along the road (world units) are placed across it in lane units (0..7, from the lane points
    -- of section s); the lane picked is the candidate farthest from them (ties go to the preferred `lane`), and the
    -- lane followed moves towards it by `lstep` a field.
    local la = base + (s * 8) * 16
    local lb = base + (s * 8 + 7) * 16
    local lx0, lz0 = s32(read_h(la, 4)), s32(read_h(la + 4, 4))
    local lvx, lvz = s32(read_h(lb, 4)) - lx0, s32(read_h(lb + 4, 4)) - lz0
    local lv2 = lvx * lvx + lvz * lvz
    local q0 = base + ((sec % n) * 8 + 3) * 16
    local q1 = base + (((sec + 1) % n) * 8 + 3) * 16
    local ux, uz = s32(read_h(q1, 4)) - s32(read_h(q0, 4)), s32(read_h(q1 + 4, 4)) - s32(read_h(q0 + 4, 4))
    local ul = math.sqrt(ux * ux + uz * uz)
    local others = {}
    if ul > 0 and lv2 > 0 then
        ux, uz = ux / ul, uz / ul
        for i = 1, read_h(0x0607ea98, 4) - 1 do
            local o = 0x06078900 + i * 0x268
            local ox, oz = s32(read_h(o + 0x10, 4)), s32(read_h(o + 0x18, 4))
            local along = (ox - x) * ux + (oz - z) * uz
            if along > -ap.back and along < ap.ahead then
                others[#others + 1] = ((ox - lx0) * lvx + (oz - lz0) * lvz) / lv2 * 7
            end
        end
    end
    local want = ap.lane
    if #others > 0 then
        local best, bestv = ap.lane, -1
        for c = 1, 6, 0.5 do
            local m = 99
            for _, t in ipairs(others) do m = math.min(m, math.abs(c - t)) end
            local v = math.min(m, ap.clear) - 0.01 * math.abs(c - ap.lane)
            if v > bestv then best, bestv = c, v end
        end
        want = best
    end
    ap.cur = ap.cur or ap.lane
    if ap.cur < want then ap.cur = math.min(want, ap.cur + ap.lstep)
    elseif ap.cur > want then ap.cur = math.max(want, ap.cur - ap.lstep) end
    local lane = ap.cur
    local l0 = math.floor(lane)
    local l1 = math.min(l0 + 1, 7)
    local w = lane - l0
    local p0, p1 = base + (s * 8 + l0) * 16, base + (s * 8 + l1) * 16
    local tx = s32(read_h(p0, 4)) * (1 - w) + s32(read_h(p1, 4)) * w
    local tz = s32(read_h(p0 + 4, 4)) * (1 - w) + s32(read_h(p1 + 4, 4)) * w
    local hist = ap.hist
    hist[#hist + 1] = {x, z}
    if #hist > 5 then table.remove(hist, 1) end
    local buttons = {["P1 C"] = true}
    local err = 0
    local px, pz = hist[1][1], hist[1][2]
    local vx, vz = x - px, z - pz
    if vx * vx + vz * vz > 0 then
        local dx, dz = tx - x, tz - z
        err = math.atan(vx * dz - vz * dx, vx * dx + vz * dz)
        -- PD on the bearing error (its change over 4 fields), steering lags the wheel's ramp.
        local e = err + ap.kd * (err - (ap.last_err or err))
        ap.errs = ap.errs or {}
        table.insert(ap.errs, err)
        if #ap.errs > 4 then ap.last_err = table.remove(ap.errs, 1) end
        if e * ap.sign > ap.dead then buttons["P1 Right"] = true
        elseif e * ap.sign < -ap.dead then buttons["P1 Left"] = true end
        -- Speed by the bend ahead: the turn of the centre line from section s+1 to s+1+cl (radians); above `curv`
        -- lift off over speed vlift, brake (B) over vbrake. Far off the line (|err| > lift) lift as well.
        local function dir(k)
            local q0 = base + (((sec + k) % n) * 8 + 3) * 16
            local q1 = base + (((sec + k + 1) % n) * 8 + 3) * 16
            return s32(read_h(q1, 4)) - s32(read_h(q0, 4)), s32(read_h(q1 + 4, 4)) - s32(read_h(q0 + 4, 4))
        end
        local ax, az = dir(1)
        local bx, bz = dir(1 + ap.cl)
        ap.bend = math.abs(math.atan(ax * bz - az * bx, ax * bx + az * bz))
        local speed = s32(read_h(obj + 0xc, 4))
        if ap.bend > ap.curv and speed > ap.vlift then buttons["P1 C"] = nil end
        if ap.bend > ap.curv and speed > ap.vbrake then buttons["P1 B"] = true end
        if math.abs(err) > ap.lift then buttons["P1 C"] = nil end
        if ap.pit == "line" then
            buttons["P1 C"], buttons["P1 B"] = nil, nil
            local speed = s32(read_h(obj + 0xc, 4))
            if speed > ap.v1 + 5000 then buttons["P1 B"] = true elseif speed < ap.v1 - 5000 then buttons["P1 C"] = true end
        end
    end
    local line = string.format("%d\t%d\t%d\t%d\t%d\t%d\t%.2f\t%d\t%d\t%.3f\t%s\n", f, sec,
        s32(read_h(obj + 0x228, 4)), x, z, s32(read_h(obj + 0xc, 4)), ap.bend,
        s32(read_h(0x0607eaac, 4)), s32(read_h(0x0607ebd0, 4)), err,
        (buttons["P1 Right"] and "R" or (buttons["P1 Left"] and "L" or "-")) ..
        (buttons["P1 C"] and "C" or "") .. (buttons["P1 B"] and "B" or "") .. string.format("@%.2f/%d", lane, #others))
    return buttons, line
end

-- Adds frame f's autopilot buttons to the ranges per button (for autopilot.inp).
local function autopilot_record(f, buttons)
    for name, _ in pairs(buttons) do
        local r = autopilot.runs[name]
        if r and r.last == f - 1 then r.last = f
        else
            if r then autopilot.done = autopilot.done or {}; table.insert(autopilot.done, {r.first, r.last, name}) end
            autopilot.runs[name] = {first = f, last = f}
        end
    end
end

local function autopilot_write()
    local done = autopilot.done or {}
    for name, r in pairs(autopilot.runs) do done[#done + 1] = {r.first, r.last, name} end
    table.sort(done, function(a, b) return a[1] < b[1] or (a[1] == b[1] and a[3] < b[3]) end)
    local fo = assert(io.open(out .. "autopilot.inp", "w"))
    for _, d in ipairs(done) do
        local name = d[3]:gsub(" ", "_")
        if d[1] == d[2] then fo:write(string.format("%d %s\n", d[1], name))
        else fo:write(string.format("%d-%d %s\n", d[1], d[2], name)) end
    end
    fo:close()
end

local function u32(domain, addr)
    local b = memory.read_bytes_as_array(addr, 4, domain)
    return ((b[1] * 256 + b[2]) * 256 + b[3]) * 256 + b[4]
end

-- A work RAM-H value of `size` bytes (1, 2 or 4) at a Saturn address (0x06xxxxxx).
read_h = function(addr, size)
    local o = addr & 0xFFFFF
    if size == 1 then return memory.read_u8(o, H) end
    if size == 2 then return memory.read_u16_be(o, H) end
    return u32(H, o)
end

-- "addr:size,..." -> {{addr, size}, ...}
local function parse_words(list)
    local words = {}
    for item in list:gmatch("[^,]+") do
        local a, s = item:match("^(%x+):(%d)$")
        assert(a, "bad address:size item " .. item)
        words[#words + 1] = {addr = tonumber(a, 16), size = tonumber(s), last = nil}
    end
    return words
end

local function dump(domain, path)
    local f = assert(io.open(path, "wb"))
    local size = memory.getmemorydomainsize(domain)
    local chunk = 0x10000
    for base = 0, size - 1, chunk do
        local bytes = memory.read_bytes_as_array(base, chunk, domain)
        local parts = {}
        for i = 1, chunk, 4096 do
            parts[#parts + 1] = string.char(table.unpack(bytes, i, math.min(i + 4095, chunk)))
        end
        f:write(table.concat(parts))
    end
    f:close()
end

local function load_input(path)
    local by_frame = {}
    if not path then return by_frame end
    local f = assert(io.open(root .. path, "r"))
    for line in f:lines() do
        -- "<frame> <buttons>", "<first>-<last> <buttons>" or "<first>-<last>/<period>x<hold> <buttons>"
        -- (from first to last, every period frames, held for hold frames). '#' starts a comment. Button names as
        -- buttons.txt lists them, with "_" for a space (P1_Start).
        line = line:gsub("#.*", "")
        local a, b, period, hold, buttons = line:match("^%s*(%d+)-(%d+)/(%d+)x(%d+)%s+(%S+)")
        if not a then
            a, b, buttons = line:match("^%s*(%d+)-(%d+)%s+(%S+)")
            period, hold = nil, nil
        end
        if not a then
            a, buttons = line:match("^%s*(%d+)%s+(%S+)")
            b = a
        end
        if a then
            -- "name=value" sets an analog input (the 3D pad: P1_StickX / P1_StickY 0-65535, rest 32768; P1_L /
            -- P1_R 0-65535, rest 0); a bare name is a button (or an analog trigger fully pressed).
            local set = {}
            for item in buttons:gmatch("[^,]+") do
                local name, value = item:match("^([^=]+)=(%d+)$")
                if name then set[(name:gsub("_", " "))] = tonumber(value)
                else set[(item:gsub("_", " "))] = true end
            end
            a, b = tonumber(a), tonumber(b)
            period, hold = tonumber(period or 1), tonumber(hold or 1)
            for f = a, b do
                if (f - a) % period < hold then
                    local cur = by_frame[f] or {}
                    for k, v in pairs(set) do cur[k] = v end
                    by_frame[f] = cur
                end
            end
        end
    end
    f:close()
    return by_frame
end

local function main()
    if state_load then
        savestate.load(root .. state_load)
        local sf = assert(io.open(out .. "state_loaded.txt", "w"))
        sf:write(string.format("%s\t%d\n", state_load, emu.framecount()))
        sf:close()
    end
    local input = load_input(input_path)
    local bf = assert(io.open(out .. "buttons.txt", "w"))
    local names = {}
    for k, _ in pairs(joypad.get()) do names[#names + 1] = k end
    table.sort(names)
    for _, k in ipairs(names) do bf:write(k .. "\n") end
    bf:close()
    -- axes.txt: the analog inputs (numbers in joypad.get) with their resting value; empty for the digital pad.
    local axf = assert(io.open(out .. "axes.txt", "w"))
    local cur = joypad.get()
    for _, k in ipairs(names) do
        if type(cur[k]) == "number" then axf:write(string.format("%s\t%s\n", k, tostring(cur[k]))) end
    end
    axf:close()
    -- The 3D pad: its rest values, and the input files' names for it (P1_StickX / P1_StickY for the stick axes;
    -- P1_Up etc. for its D-pad, so digital scripts run on it unchanged).
    local axes = {}
    for _, k in ipairs(names) do
        if type(cur[k]) == "number" and k:match("^P%d+ ") then axes[k] = cur[k] end
    end
    local alias = {}
    if cur["P1 D-Pad Up"] ~= nil then
        alias["P1 StickX"] = "P1 Analog Left / Right"
        alias["P1 StickY"] = "P1 Analog Up / Down"
        for _, d in ipairs({"Up", "Down", "Left", "Right"}) do alias["P1 " .. d] = "P1 D-Pad " .. d end
        -- The mode switch (the core starts the pad in digital mode).
        for k, _ in pairs(cur) do
            if k:match("^P1 Mode: Set Analog") then alias["P1 AnalogMode"] = k end
            if k:match("^P1 Mode: Set Digital") then alias["P1 DigitalMode"] = k end
        end
    end
    -- Every controller button (P1..P12; not the console's Power / Reset / tray) is forced up unless the script
    -- presses it, so a pad or keyboard touched while the hidden boot runs (before a -Live run's hand-over) cannot
    -- reach the game: the oracle's input is the script's alone (the owner's analog drive live2 left the intro at
    -- 1694 on such presses, unrecorded).
    local pad_buttons = {}
    for _, k in ipairs(names) do
        if type(cur[k]) == "boolean" and k:match("^P%d+ ") and not k:match("^P13 ") then pad_buttons[k] = true end
    end
    apply_pad = function(pad)
        local buttons, analog = {}, {}
        for k, _ in pairs(pad_buttons) do buttons[k] = false end
        for k, v in pairs(axes) do analog[k] = v end
        for k, v in pairs(pad or {}) do
            local name = alias[k] or k
            if axes[name] ~= nil then analog[name] = (v == true) and 65535 or v
            else buttons[name] = true end
        end
        if next(buttons) then joypad.set(buttons) end
        if next(axes) then joypad.setanalog(analog) end
    end
    live_axes = axes
    live_alias = {}
    for k, v in pairs(alias) do live_alias[v] = k end

    if live_from ~= 0 then
        client.speedmode(6400)
        if client.invisibleemulation then client.invisibleemulation(true) end
    end
    if live_from >= 0 then
        local lf = assert(io.open(out .. "live.inp", "w"))
        lf:write(string.format("# live from frame %d (trace.lua SPE_TRACE_LIVE)\n", live_from))
        lf:flush()
        live = {runs = {}, axis_runs = {}, file = lf}
        live.write = function(r, name)
            local n = name:gsub(" ", "_")
            if r.first == r.last then lf:write(string.format("%d %s\n", r.first, n))
            else lf:write(string.format("%d-%d %s\n", r.first, r.last, n)) end
            lf:flush()
        end
    end
    local hashes = assert(io.open(out .. "hashes.tsv", "w"))
    hashes:write("frame\twram_h_sha256\twram_l_sha256\n")
    local scene_words = parse_words(env("SPE_TRACE_SCENE", ""))
    local scenes, last_scene = nil, nil
    if #scene_words > 0 then
        scenes = assert(io.open(out .. "scenes.tsv", "w"))
        scenes:write("frame\told\tnew\n")
    end
    local watches = parse_words(env("SPE_TRACE_WATCH", ""))
    local watch = nil
    if #watches > 0 then
        watch = assert(io.open(out .. "watch.tsv", "w"))
        watch:write("frame\taddress\tvalue\n")
    end
    -- SPE_TRACE_EXEC "0602d6fa,0602d74e[@first-last]": exec.tsv logs the master SH-2's registers each time it runs one
    -- of these addresses (event.onmemoryexecute), within the frame range when one is given.
    local exec_spec = env("SPE_TRACE_EXEC", "")
    if exec_spec ~= "" then
        local list, range = exec_spec:match("^([^@]+)@?(.*)$")
        local lo, hi = range:match("^(%d+)-(%d+)$")
        lo, hi = tonumber(lo or 0), tonumber(hi or 1e12)
        local ex = assert(io.open(out .. "exec.tsv", "w"))
        local regs = {"R0", "R1", "R2", "R3", "R4", "R5", "R6", "R7", "R8", "R9", "R10", "R11", "R12", "R13", "R14",
                      "R15", "PR", "MACH", "MACL"}
        ex:write("frame\taddress\t" .. table.concat(regs, "\t") .. "\n")
        for a in list:gmatch("[^,]+") do
            local addr = tonumber(a, 16)
            event.onmemoryexecute(function()
                local f = emu.framecount()
                if f < lo or f > hi then return end
                local r = emu.getregisters()
                local row = {}
                for _, k in ipairs(regs) do
                    local v = r["M" .. k] or r[k] or r["Master " .. k] or -1
                    row[#row + 1] = string.format("%08x", v % 0x100000000)
                end
                ex:write(string.format("%d\t%08x\t%s\n", f, addr, table.concat(row, "\t")))
                ex:flush()
            end, addr)
        end
        local r = emu.getregisters()
        local keys = {}
        for k, _ in pairs(r) do keys[#keys + 1] = k end
        table.sort(keys)
        local kf = assert(io.open(out .. "registers.txt", "w"))
        kf:write(table.concat(keys, "\n") .. "\n")
        kf:close()
    end
    local aplog = nil
    if autopilot then
        aplog = assert(io.open(out .. "autopilot.tsv", "w"))
        aplog:write("frame\tsection\tlap\tx\tz\tspeed\tbend\ttime\trace_frames\terr\tsteer\n")
    end
    while emu.framecount() < frames do
        local f = emu.framecount()
        local pad = input[f]
        local playing = live and f >= live_from
        if playing and f == live_from and live_from > 0 then
            client.speedmode(100)
            if client.invisibleemulation then client.invisibleemulation(false) end
        end
        if playing then pad = nil end
        if autopilot then
            local ab, line = autopilot_step(f)
            if next(ab) then
                local merged = {}
                for k, _ in pairs(pad or {}) do merged[k] = true end
                for k, _ in pairs(ab) do merged[k] = true end
                pad = merged
                autopilot_record(f, ab)
            end
            if line and f % 2 == 0 then aplog:write(line) end
        end
        -- Names carry their "P1 " prefix: no controller argument. While a person plays, the axes are theirs.
        if playing then
            if pad then joypad.set(pad) end
        else
            apply_pad(pad)
        end
        emu.frameadvance()
        if playing then
            live_step(f, joypad.get())  -- the pad the core read for frame f, as an input file would set it
            if watch then watch:flush() end
        end
        f = emu.framecount()
        for _, inj in ipairs(injects) do
            if f >= inj.first and f <= inj.last then
                for _, c in ipairs(inj.chunks) do memory.write_bytes_as_array(c.addr, c.bytes, c.domain) end
            end
        end
        if scenes then
            local parts = {}
            for _, w in ipairs(scene_words) do
                parts[#parts + 1] = string.format("%0" .. (w.size * 2) .. "x", read_h(w.addr, w.size))
            end
            local scene = table.concat(parts, "/")
            if scene ~= last_scene then
                scenes:write(string.format("%d\t%s\t%s\n", f, last_scene or "-", scene))
                scenes:flush()
                last_scene = scene
            end
        end
        for _, w in ipairs(watches) do
            local v = read_h(w.addr, w.size)
            if v ~= w.last then
                watch:write(string.format("%d\t%08x\t%x\n", f, w.addr, v))
                w.last = v
            end
        end
        if shot_every > 0 and f % shot_every == 0 and f >= shot_from and (shot_to == 0 or f <= shot_to) then
            client.screenshot(out .. string.format("shot_%05d.png", f))
        end
        if state_saves[f] then savestate.save(out .. string.format("state_%d.State", f)) end
        if f % 60 == 0 then
            hashes:write(string.format("%d\t%s\t%s\n", f, memory.hash_region(0, 0x100000, H),
                memory.hash_region(0, 0x100000, L)))
        end
        if dumps[f] then
            dump(H, out .. string.format("wramh_%d.bin", f))
            dump(L, out .. string.format("wraml_%d.bin", f))
            -- Video memory for renderer checks, with the screenshot of this frame and of the next. The VDP2 state
            -- dumped at f is what dump_<f+1>.png shows (Stratos D0002 "Presentation phase").
            dump("VDP1 Ram", out .. string.format("vdp1_%d.bin", f))
            dump("VDP1 Framebuffer", out .. string.format("vdp1fb_%d.bin", f))
            dump("VDP2 Ram", out .. string.format("vdp2_%d.bin", f))
            dump("VDP2 CRam", out .. string.format("cram_%d.bin", f))
            client.screenshot(out .. string.format("dump_%d.png", f))
            shot_next = f + 1
        elseif shot_next == f then
            client.screenshot(out .. string.format("dump_%d.png", f))
        end
    end
    if scenes then scenes:close() end
    if watch then watch:close() end
    if live then
        for name, r in pairs(live.runs) do live.write(r, name) end
        for name, r in pairs(live.axis_runs) do live.write(r, name .. r.value) end
        live.file:close()
    end
    if aplog then
        aplog:close()
        autopilot_write()
    end
    hashes:close()
end

local ok, err = pcall(main)
local log = io.open(out .. "result.txt", "w")
if log then
    log:write(ok and "ok\n" or ("error: " .. tostring(err) .. "\n"))
    log:close()
end
client.exit()
