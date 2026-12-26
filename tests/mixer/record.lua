-- Writes the voices before and after every call of the original mixer, and the samples it made.
dofile(os.getenv("CAPTURE_LUA"))
local out = assert(io.open(os.getenv("MIXER_LOG"), "wb"))
local slots = tonumber(os.getenv("MIXER_VOICES"))
local voices, left, right, back

local function finished()
    if not left then return end
    out:write(voices, emu:readRange(slots, 0x80), emu:readRange(left, 0x108), emu:readRange(right, 0x108))
    out:flush()
    left = nil
end

emu:setBreakpoint(function()
    voices = emu:readRange(slots, 0x80)
    left, right = emu:readRegister("r2"), emu:readRegister("r3")
    if not back then
        back = emu:readRegister("r14") & ~1
        emu:setBreakpoint(finished, back)
    end
end, tonumber(os.getenv("MIXER_START")))
