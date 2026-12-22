-- tags: m1
-- With balance on, losing one of four engines costs a quarter of the push and the nose stays put. With it off, the ship turns.
local function motion() return sg.get("/ships/red_1/motion") end

local function setup()
    sg.ship.spawn{ type = "x_wing_t65b", id = "red_1", side = "rebel" }
    sg.helm.set_throttle{ ship = "/ships/red_1", value = 1 }
    sg.after(1, "kill")
end

local speed
local function kill()
    speed = motion().speed_mps
    sg.damage.set_component{ ship = "/ships/red_1", component = "engine_s_d", health_frac = 0 }
    sg.after(2, "balanced")
end

local function balanced()
    local m = motion()
    sg.test.near(m.speed_mps - speed, 90, 3, "three engines give 45 m/s2 for two seconds")
    sg.test.expect(math.abs(m.face.yaw_deg) < 1 and math.abs(m.face.pitch_deg) < 1, "the flight computer holds the nose")
    sg.helm.set_assist{ ship = "/ships/red_1", rotation = false }
    sg.after(1, "unbalanced")
end

local function unbalanced()
    sg.test.expect(motion().turn_rate_dps > 40, "without it the ship turns")
    sg.test.finish()
end

sg.scenario{ seed = 1, limit_s = 6, setup = setup, handlers = { kill = kill, balanced = balanced, unbalanced = unbalanced } }
