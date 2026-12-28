-- The data stage: the user's four variants, each the copy of its base with the model in assets/<id>.glb (skinned to the
-- base's skeleton by its BW_s00_bNNN joints, so the base's own clips move it), and the herds' component for the sea
-- turtles' life (serapeum_library.herds.define_data)
require("serapeum_library.herds").define_data(require("animals.spec"))
