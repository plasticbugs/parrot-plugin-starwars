-- swmame.lua: MAME's Star Wars for test/run.sh's starwars-mame, which runs
-- it headless (-autoboot_script). Presses coin and fire at the seconds in
-- SW_KEYS ("12:coin 13:fire"), each for 0.2 s, and prints the shields the
-- game holds ($4860 of its RAM, MAME's) at the second SW_PEEK:
-- "shields 9 at 16 s". (A soft reset runs this again: hence the global.)
if not _G.sw_test then
  _G.sw_test = true
  local ports = manager.machine.ioport.ports
  local function field(port, name)
    for _, f in pairs(ports[port].fields) do if f.name == name then return f end end
  end
  local press = {coin = {field(":IN0", "Coin 1")}, fire = {field(":IN0", "P1 Button 1"), field(":IN1", "P1 Button 2")}}
  local ev = {}
  for at, what in string.gmatch(os.getenv("SW_KEYS") or "", "([%d.]+):(%a+)") do ev[#ev + 1] = {t = tonumber(at), what = what} end
  local peek = tonumber(os.getenv("SW_PEEK") or "16")
  local sp = manager.machine.devices[":maincpu"].spaces["program"]
  local ei, rel, done = 1, {}, false
  _G.sw_sub = emu.add_machine_frame_notifier(function()
    local now = manager.machine.time:as_double()
    while ev[ei] and ev[ei].t <= now do
      for _, f in ipairs(press[ev[ei].what]) do f:set_value(1); rel[#rel + 1] = {t = now + 0.2, f = f} end
      ei = ei + 1
    end
    for i = #rel, 1, -1 do if rel[i].t <= now then rel[i].f:set_value(0); table.remove(rel, i) end end
    if not done and now >= peek then
      print(string.format("shields %d at %d s", sp:read_u8(0x4860), peek))
      done = true
    end
  end)
end
