-- The data stage: the plants' kinds, from the pictures and models in assets/ and the table in scripts/kinds.lua
require("serapeum_library.kinds").listed(require("plants.kinds"))
