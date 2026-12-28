-- The probe of loads.py: RAM when the start is over and the first scene begins.
local pinesy = ...
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local at = {}
for l in io.lines(os.getenv("CRUISE_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
P = {}
P.frame = emu.add_machine_frame_notifier(function()
    if P.set or m.time:as_double() < 11 or mem:read_u8(at.show_black) == 0 then return end
    P.set = true
    P.tap = mem:install_read_tap(at.sound_start, at.sound_start, "start", function()
        if P.done then return end
        P.done = true
        local out = assert(io.open(os.getenv("CRUISE_OUT"), "wb"))
        for page = 48, 175 do out:write(pinesy.ram_read(0x40000 + page * 0x2000, 0x2000)) end
        out:write(pinesy.ram_read(0x40000 + 11 * 0x2000, 0x2000))
        out:close()
        print(string.format("harness: ready at %.2f", m.time:as_double()))
        m:exit()
    end)
end)
