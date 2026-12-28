-- The probe of still.py: lockstep.lua, until the pass CRUISE_STILL. Then the rules stop, the
-- moves come to their end, and it saves the screen and the original's memory.
assert(loadfile(os.getenv("CRUISE_HERE") .. "/lockstep.lua"))(...)
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local ram = emu.item(m.devices[":ram"].items["0/m_pointer"])
local at = {}
for l in io.lines(os.getenv("CRUISE_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
local stop, count, wait = tonumber(os.getenv("CRUISE_STILL")), 0, nil
STILL = {}
STILL.frame = emu.add_machine_frame_notifier(function()
    if not STILL.tap and m.time:as_double() > 11 and mem:read_u8(at.show_pass) ~= 0 then
        STILL.tap = mem:install_read_tap(at.show_pass, at.show_pass, "still", function()
            count = PROBE and PROBE.started and count + 1 or 0
            if wait then return end
            if count == stop then
                wait = 40
                PROBE.still = true
                -- a scenario can move the view by a change of memory: send all of it
                for name, k in pairs({ scroll_x = 32766, scroll_y = 32767 }) do mem:write_u16(at[name], 8 * mem:read_u8(k - 0x6000)) end
                mem:write_u16(at.row_y, 8 * mem:read_u8(32767 - 0x6000))
                mem:write_u8(at.row_count, 160)
                -- rules_pass is in 16K bank 23: LD HL,0; RET
                for i, v in ipairs({ 0x21, 0, 0, 0xC9 }) do ram:write(0x40000 + 23 * 0x4000 + at.rules_pass - 0xC000 + i - 1, v) end
            end
        end)
    end
    if wait then
        wait = wait - 1
        if wait == 3 then m.screens[":screen"]:snapshot() end
        if wait == 0 then
            local out = assert(io.open(os.getenv("CRUISE_OUT") .. ".mem", "wb"))
            out:write(ram:read_block(0x40000 + 48 * 0x2000, 49152))
            out:close()
            print("harness: still at pass " .. count)
            m:exit()
        end
    end
end)
