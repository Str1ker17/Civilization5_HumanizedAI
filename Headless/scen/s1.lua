local x, y = Arena.Setup(4)
Arena.Unit(2, "UNIT_WARRIOR", { x, y }, 0, "target")
Arena.Unit(1, "UNIT_ARCHER", Arena.Step(x, y, { DirectionTypes.DIRECTION_WEST, 3 }), 0, "archer")
Arena.Begin(1, 2)
