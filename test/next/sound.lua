-- The probe of sound.py: lockstep.lua, and the levels that the program makes for the DAC in
-- each frame, with the pass. Writes CRUISE_OUT.levels.
assert(loadfile(os.getenv("CRUISE_HERE") .. "/lockstep.lua"))(...)
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local at = {}
for l in io.lines(os.getenv("CRUISE_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if not n then n, a = l:match("^sound_c__([%w_]+)%s+= %$(%x+) ;") end
    if n then at[n] = tonumber(a, 16) end
end
local out = assert(io.open(os.getenv("CRUISE_OUT") .. ".levels", "wb"))
SOUND = {}
SOUND.frame = emu.add_machine_frame_notifier(function()
    if SOUND.tap or m.time:as_double() < 11 or mem:read_u8(at.sound_frame) == 0 then return end
    -- line_now runs once in sound_frame, when the levels of the frame are ready
    SOUND.tap = mem:install_read_tap(at.line_now, at.line_now, "levels", function()
        local n = mem:read_u16(at.lines)
        if n > 200 and n < 330 then out:write(string.pack("<I2", n), mem:read_range(at.made, at.made + n - 1, 8)) out:flush() end
    end)
end)
