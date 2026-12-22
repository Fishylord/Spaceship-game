-- tags: m0
-- An object with no forces keeps its speed; positions and turns must match the maths.
local function setup()
    sg.ship.spawn{ type = "x_wing_t65b", id = "red_1", side = "rebel", at = { fwd_m = 1000 }, velocity = { fwd_mps = 100 } }
    sg.ship.spawn{ type = "tie_ln", id = "alpha_1", side = "empire", at = { up_m = 50 } }
    sg.ship.set_kinematics{ ship = "/ships/alpha_1", yaw_dps = 90 }
    sg.after(1, "after_one_second")
end

local function after_one_second()
    local x = sg.get("/ships/red_1/Transform/pos_m")
    sg.test.near(x.fwd_m, 1100, 1e-9, "100 m/s for one second")
    sg.test.near(x.up_m, 0, 0)
    local t = sg.get("/ships/alpha_1/Transform/rot")
    sg.test.near(t.yaw_deg, 90, 0.01, "quarter turn to the right")
    sg.test.expect(sg.query.get{ paths = "/ships/*", where = "side == 'rebel'" }.matches == 1, "one rebel ship")
    sg.test.finish()
end

sg.scenario{ seed = 1, limit_s = 5, setup = setup, handlers = { after_one_second = after_one_second } }
