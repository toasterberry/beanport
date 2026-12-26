-- Run by capture.py: plays inputs and saves pictures and RAM at chosen frames.
local job = dofile(os.getenv("CAPTURE_JOB"))
emu:reset()

local function capture(frame)
    local base = string.format("%s/%06d", job.out, frame)
    emu:screenshot(base .. ".png")
    local f = assert(io.open(base .. ".ram", "wb"))
    f:write(emu:readRange(0x02000000, 0x40000))
    f:write(emu:readRange(0x03000000, 0x8000))
    f:close()
end

local keys = 0
callbacks:add("frame", function()
    local frame = emu:currentFrame()
    keys = job.keys[frame] or keys
    emu:setKeys(keys)
    if job.captures[frame] then
        capture(frame)
    end
    if frame >= job.last then
        local f = assert(io.open(job.out .. "/done", "w"))
        f:write(tostring(frame))
        f:close()
        os.exit(0)
    end
end)
