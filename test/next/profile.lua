-- The probe of profile.py: lockstep.lua, and where the CPU is in the pictures that take
-- more than CRUISE_SLOW ms. Writes CRUISE_OUT.prof, functions with their samples of 0.2 ms.
assert(loadfile(os.getenv("CRUISE_HERE") .. "/lockstep.lua"))(...)
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem = cpu.spaces["program"]
local BANKS = { BANK_16 = "view", BANK_17 = "load", BANK_22 = "folk", BANK_23 = "sam" }
local names, ready = { main = {}, view = {}, load = {}, folk = {}, sam = {} }, 0
for l in io.lines(os.getenv("CRUISE_MAP")) do
    local n, a, rest = l:match("^([%w_]+)%s+= %$(%x+) ;(.*)")
    if n and rest:match("addr") and not n:match("^__") and not n:match("_%d+$") then
        a = tonumber(a, 16)
        if n == "_ready" then ready = a end
        local bank = rest:match("BANK_%d+")
        local where = BANKS[bank] or (not bank and a >= 0x8000 and a < 0xC000 and "main")
        if where then table.insert(names[where], { a, n }) end
    end
end
for _, t in pairs(names) do table.sort(t, function(x, y) return x[1] < y[1] end) end
local signs = {}        -- the first bytes of each bank; the view changes its own
for n, v in os.getenv("CRUISE_SIGNS"):gmatch("(%w+)=(%d+)") do signs[tonumber(v)] = n end
local limit = tonumber(os.getenv("CRUISE_SLOW")) / 1000
local total, now, since = {}, {}, 0
PROFILE = coroutine.create(function()
    while m.time:as_double() < 21 do emu.wait(0.05) end
    PROFILE_READY = mem:install_write_tap(ready, ready, "prof", function(_, v)
        local t = m.time:as_double()
        if v == 0 then now, since = {}, t
        elseif since > 0 and t - since > limit and t - since < 0.15 then
            for k, c in pairs(now) do total[k] = (total[k] or 0) + c end
            total.pictures = (total.pictures or 0) + 1
        end
    end)
    local count = 0
    while true do
        emu.wait(0.0002)
        local pc, where = cpu.state["PC"].value, "main"
        if pc >= 0xC000 then where = signs[mem:read_u32(0xC000)] or "view" end
        local best = "?"
        for _, e in ipairs(names[where] or {}) do if e[1] > pc then break end best = e[2] end
        local k = where .. best
        now[k] = (now[k] or 0) + 1
        count = count + 1
        if count % 10000 == 0 then
            local t = {}
            for n, c in pairs(total) do t[#t + 1] = { c, n } end
            table.sort(t, function(a, b) return a[1] > b[1] end)
            local f = assert(io.open(os.getenv("CRUISE_OUT") .. ".prof", "w"))
            for i = 1, math.min(40, #t) do f:write(t[i][1], " ", t[i][2], "\n") end
            f:close()
        end
    end
end)
coroutine.resume(PROFILE)
