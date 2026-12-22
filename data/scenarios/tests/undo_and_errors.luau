-- tags: m0
-- A refused command changes nothing, and undo gives back exactly the same state.
local function fails(code, fn, ...)
    local worked, why = pcall(fn, ...)
    sg.test.expect(not worked, "should have been refused with " .. code)
    sg.test.expect(string.find(why, code, 1, true) ~= nil, "wanted " .. code .. ", got: " .. tostring(why))
end

local function setup()
    local empty = sg.hash()
    fails("unknown_target", sg.ship.spawn, { type = "x_wing", id = "red_1" })
    fails("bad_argument", sg.ship.spawn, { type = "tie_ln", id = "Bad Name" })
    fails("bad_argument", sg.ship.spawn, { type = "tie_ln", id = "a", colour = "blue" })
    fails("precondition_failed", sg.cmd.undo, {})
    sg.test.expect(sg.hash() == empty, "refused commands must change nothing")

    sg.cmd.batch{ items = {
        { cmd = "ship.spawn", args = { type = "tie_ln", id = "a" } },
        { cmd = "ship.spawn", args = { type = "tie_ln", id = "b" } },
        { cmd = "ship.set_kinematics", args = { ship = "/ships/b", velocity = { fwd_mps = 10 } } } } }
    local both = sg.hash()
    fails("unknown_target", sg.cmd.batch, { items = {
        { cmd = "ship.despawn", args = { ship = "/ships/a" } },
        { cmd = "ship.despawn", args = { ship = "/ships/nobody" } } } })
    sg.test.expect(sg.hash() == both, "a failed batch must be rolled back")

    sg.ship.despawn{ ship = "/ships/a" }
    sg.test.expect(sg.get("/ships/a") == nil, "gone")
    sg.cmd.undo{ count = 1 }
    sg.test.expect(sg.hash() == both, "undo brings it back")
    sg.cmd.undo{ count = 1 }
    sg.test.expect(sg.hash() == empty, "undo empties the world")
    sg.cmd.redo{ count = 1 }
    sg.test.expect(sg.hash() == both, "redo brings both back")
    sg.test.finish()
end

sg.scenario{ setup = setup, limit_s = 1 }
