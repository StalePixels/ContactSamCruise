-- The probe of lockstep.py. It gives the program on the Next the random numbers, the
-- frame counts, the keys and the changes of a log of the original, and writes the state of
-- the rules after each pass, and the time of the work for each picture.
--   CRUISE_MAP the link map    CRUISE_EVENTS what the log has between the states
--   CRUISE_OUT the file to write    CRUISE_MODE the mode of the scenario
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem = cpu.spaces["program"]
local at = {}
for l in io.lines(os.getenv("CRUISE_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
local lines = {}
for l in io.lines(os.getenv("CRUISE_EVENTS")) do lines[#lines + 1] = l end
local out = assert(io.open(os.getenv("CRUISE_OUT"), "wb"))
local times = {}
local next_line, feeding, over, pass = 1, false, false, 0

local function finish(why)
    if over then return end
    over = true
    out:close()
    local f = assert(io.open(os.getenv("CRUISE_OUT") .. ".txt", "w"))
    f:write(why, "\n", table.concat(times, "\n"), "\n") f:close()
    m:exit()
end

local function take(kind)
    local v = lines[next_line] and lines[next_line]:match("^" .. kind .. " (%d+)")
    if v then next_line = next_line + 1 end
    return tonumber(v)
end
local function need(kind)
    if not feeding then return 0 end
    local v = take(kind)
    if not v then finish("in pass " .. pass + 1 .. " the rules want " .. kind .. ", the original has " .. tostring(lines[next_line])) end
    return v or 0
end

-- where the rules find an address of the original
local function place(a)
    if a >= 0xA000 then return a - 0x8000 end
    if a < 0x6100 then return a + 0x0C00 end
    return a - 0x6000
end

local function pass_ends()
    if not feeding or over or PROBE.still then return end       -- still.lua stops the rules
    if lines[next_line] ~= "P" then finish("in pass " .. pass + 1 .. " the original has " .. tostring(lines[next_line]) .. " more") return end
    next_line = next_line + 1
    pass = pass + 1
    local t = { mem:read_range(place(32512), place(32767), 8) }
    for p = 215, 221 do t[#t + 1] = mem:read_range(place(p * 256), place(p * 256 + 124), 8) end
    for p = 222, 230 do t[#t + 1] = mem:read_range(place(p * 256), place(p * 256 + 31), 8) end
    out:write(table.concat(t))
    while lines[next_line] and lines[next_line]:match("^W") do
        local a, v = lines[next_line]:match("^W (%d+) (%d+)")
        a, v = tonumber(a), tonumber(v)
        mem:write_u8(place(a), v)
        -- the program's own place of the view goes with it
        if a == 32766 then mem:write_u16(at.scroll_x, 8 * v) end
        if a == 32767 then mem:write_u16(at.scroll_y, 8 * v) mem:write_u16(at.row_y, 8 * v) mem:write_u8(at.row_count, 160) end
        next_line = next_line + 1
    end
    if not lines[next_line] then finish("END") end
end

local function patch(name, ...)
    for i, v in ipairs({ ... }) do mem:write_u8(at[name] + i - 1, v) end
end

local set = false
PROBE = {}
PROBE.frame = emu.add_machine_frame_notifier(function()
    if set or m.time:as_double() < 11 or mem:read_u8(at.chance) == 0 then return end
    set = true
    patch("chance", 0x3A, 0xF0, 0xBF, 0x6F, 0xC9)               -- LD A,(0xBFF0); LD L,A; RET
    patch("key_get", 0x3A, 0xF1, 0xBF, 0x6F, 0xC9)
    patch("frames_now", 0x2A, 0xF2, 0xBF, 0xC9)                 -- LD HL,(0xBFF2); RET
    PROBE.mode = mem:install_write_tap(place(65518), place(65518), "mode", function(_, v)
        if v == 0 and not feeding and cpu.state["PC"].value >= 0x8000 and mem:read_u8(at.sound_start) ~= 0 and PROBE.started then
            feeding = true
            return tonumber(os.getenv("CRUISE_MODE"))
        end
    end)
    PROBE.go = mem:install_read_tap(at.sound_start, at.sound_start, "go", function() PROBE.started = true end)
    PROBE.chance = mem:install_read_tap(0xBFF0, 0xBFF0, "chance", function() return need("R") end)
    PROBE.key = mem:install_read_tap(0xBFF1, 0xBFF1, "key", function() return feeding and take("K") or 0 end)
    PROBE.low = mem:install_read_tap(0xBFF2, 0xBFF2, "low", function()
        PROBE.count = need("F")
        return PROBE.count & 255
    end)
    PROBE.high = mem:install_read_tap(0xBFF3, 0xBFF3, "high", function() return PROBE.count >> 8 end)
    PROBE.pass = mem:install_read_tap(at.show_pass, at.show_pass, "pass", pass_ends)
    -- the time of the work for each picture: from the interrupt to `ready`
    PROBE.ready = mem:install_write_tap(at.ready, at.ready, "ready", function(_, v)
        local t = m.time:as_double()
        if v == 0 then
            PROBE.sent = t
            if PROBE.last and feeding then times[#times + 1] = string.format("%d %.2f %.2f", pass, ((PROBE.work or t) - PROBE.last) * 1000, (t - PROBE.last) * 1000) end
            PROBE.last = t
            PROBE.work = nil
        else
            PROBE.work = t
        end
    end)
end)
