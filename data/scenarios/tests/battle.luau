-- tags: m2
-- A battle between ships that fly themselves. Its end state must be the same with any number of workers.
local function add(type, id, side, stance, right, up, fwd, yaw)
    sg.ship.spawn{ type = type, id = id, side = side, stance = stance, at = { right_m = right, up_m = up, fwd_m = fwd }, face = { yaw_deg = yaw } }
end

local function setup()
    add("mc_cruiser", "home", "rebel", "hostile", 0, 0, -3000, 0)
    add("isd_imperial_1", "destroyer", "empire", "hostile", 0, 100, 3000, 180)
    add("venator", "carrier", "rebel", "hostile", 1800, -200, -3600, 0)
    add("cr90_corvette", "trader", "rebel", "passive", 900, 0, -1500, 0)
    add("sword_frigate", "bystander", "imperium", "neutral", -4000, 0, 0, 0)
    for i = 0, 3 do
        add("x_wing_t65b", "red_" .. i, "rebel", "hostile", i * 50, 200, -1500, 0)
        add("tie_ln", "tie_" .. i, "empire", "hostile", i * 50, 200, 1500, 180)
    end
    sg.after(20, "after_a_while")
end

local function after_a_while()
    sg.test.expect(sg.query.get{ paths = "/ships/*" }.matches >= 12, "all ships were made")
    sg.test.expect(sg.get("/ships/home/Pilot/foe") ~= nil, "the cruiser has found a foe")
    sg.test.finish()
end

sg.scenario{ seed = 3, limit_s = 25, setup = setup, handlers = { after_a_while = after_a_while } }
