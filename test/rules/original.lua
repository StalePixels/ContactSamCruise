-- Runs the original in a 48K Spectrum in MAME, from its memory as tools/map/orig.py
-- makes it, and logs each pass of its main loop. test/rules/rules.py starts it. The log
-- has a line for each random number (R), each frame count that a rule reads (F), each key
-- (K), each change that the scenario makes (W), each pass (P) with the state at its end,
-- and T with the pass and its time in T-states.
local out = assert(io.open(os.getenv("CRUISE_LOG"), "wb"))
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem = cpu.spaces["program"]
local PASSES = tonumber(os.getenv("CRUISE_PASSES"))
local MODE = tonumber(os.getenv("CRUISE_MODE"))

-- "key PASS CODE" and "poke PASS ADDRESS VALUE"
local todo = {}
for l in io.lines(os.getenv("CRUISE_LIST")) do
    local w, p, a, b = l:match("^(%a+) (%d+) (%d+) ?(%d*)")
    if w then
        p = tonumber(p)
        todo[p] = todo[p] or {}
        table.insert(todo[p], { w, tonumber(a), tonumber(b) })
    end
end

local pass, stopped, begin = 0, false, 0
local function pc() return cpu.state["PC"].value end
local function finish(why)
    if stopped then return end
    stopped = true
    out:write(why, "\n") out:close() m:exit()
end

local function pass_ends()
    pass = pass + 1
    local now = m.time:as_double()
    out:write(string.format("T %d %d\n", pass, math.floor((now - begin) * 3500000 + .5)))
    -- the state: 32512 to 32767, 125 bytes of each group, 32 of each other person
    local t = { "P ", tostring(pass), "\n", mem:read_range(32512, 32767, 8) }
    for p = 215, 221 do t[#t + 1] = mem:read_range(p * 256, p * 256 + 124, 8) end
    for p = 222, 230 do t[#t + 1] = mem:read_range(p * 256, p * 256 + 31, 8) end
    out:write(table.concat(t), "\n")
    if pass >= PASSES then finish("DONE") return end
    for _, e in ipairs(todo[pass] or {}) do
        if e[1] == "key" then
            mem:write_u8(23560, e[2])
            mem:write_u8(23611, mem:read_u8(23611) | 32)
        else
            mem:write_u8(e[2], e[3])
            out:write(string.format("W %d %d\n", e[2], e[3]))
        end
    end
end

-- where the original reads the frame counter for a rule: both bytes, or the high one
local both = { [28420] = true, [28440] = true, [31419] = true }
local high = { [30429] = true, [30495] = true }
local function reads(set, p) for i = 0, 3 do if set[p - i] then return true end end end

local function start()
    local f = assert(io.open(os.getenv("CRUISE_MEMORY"), "rb"))
    local code = f:read("a")
    f:close()
    for a = 23296, 23550 do mem:write_u8(a, code:byte(a + 1)) end
    for a = 23904, 65535 do mem:write_u8(a, code:byte(a + 1)) end
    taps = {
        mem:install_read_tap(23672, 23672, "frames", function(_, v)
            local p = pc()
            if p >= 61832 and p <= 61835 then
                out:write("R ", v ~ mem:read_u8(mem:read_u16(32734)), "\n")
            elseif reads(both, p) then
                out:write("F ", v | mem:read_u8(23673) << 8, "\n")
            end
        end),
        mem:install_read_tap(23673, 23673, "high", function(_, v)
            if reads(high, pc()) then out:write("F ", v << 8, "\n") end
        end),
        mem:install_read_tap(23560, 23560, "key", function(_, v)
            local p = pc()
            if p >= 60129 and p <= 60132 then out:write("K ", v, "\n") end
        end),
        -- the end of a pass: in the main loop, and in a scene
        mem:install_write_tap(32712, 32712, "end", function()
            local p = pc()
            if (p >= 61563 and p <= 61566) or (p >= 31054 and p <= 31057) then pass_ends() begin = m.time:as_double() end
        end),
    }
    -- PATCH: the start with the mode of the scenario
    mem:write_u8(23611, mem:read_u8(23611) & 223)
    out:write("M ", MODE, "\n")
    begin = m.time:as_double()
    cpu.state["IFF1"].value = 1
    cpu.state["IFF2"].value = 1
    cpu.state["SP"].value = 23898
    cpu.state["AF"].value = MODE << 8
    cpu.state["PC"].value = 61676
end

local frames = 0
NOTIFIER = emu.add_machine_frame_notifier(function()
    frames = frames + 1
    if frames == 100 then
        local ok, e = pcall(start)
        if not ok then finish("ERROR " .. tostring(e)) end
    end
end)
