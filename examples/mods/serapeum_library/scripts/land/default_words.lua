-- The ground words of every ground texture the game ships (76 textures over its 21 lands), by the 40-hex sha1 of
-- its texels: its biome and its ground, in lower case from sdk.world.words(). serapeum_library.land declares them
-- (declare_default_words), so every mod requiring the library has them; a later mod's declaration of the same
-- texture, and a player's renamed file, override them. Looked at texture by texture (docs: the land texture words)
return {
	["01f7aae2044f31c7f9d6ef72a1c6b7fb58a9ef76"] = { biome = "meadow", ground = "grass" }, -- green grass, even
	["065d25bf6aa238c9b1c32a026f3ddc7f3a59504e"] = { biome = "desert", ground = "rock" }, -- orange-red streaked rock
	["0869b1933c0194185979a74aeff6d37ae3fd2423"] = { biome = "desert", ground = "rock" }, -- orange mottled rock
	["0ab3083eb4e0a6798f17c50750a0b518ee03f774"] = { biome = "desert", ground = "sand" }, -- orange sand
	["0c6db8f9e5e6135acc5acbd2638534f6e4fd923f"] = { biome = "mountain", ground = "rock" }, -- dark grey-green rock
	["0cc6a68f147ba0fd00eb93b39dd142cc72032b5a"] = { biome = "meadow", ground = "grass" }, -- bright green grass, mottled
	["0d5e47873371d10da6e8a5e82ac84ad01a71ae45"] = { biome = "desert", ground = "rock" }, -- red-brown streaked rock
	["1620548892a802d7c25b877c335c79cfca062e6f"] = { biome = "volcanic", ground = "soil" }, -- dark red striped (?)
	["16931e9d6466cad0430399e32c14bd828bc35ae8"] = { biome = "meadow", ground = "soil" }, -- brown cracked earth (paths, farmland); paths and farmland
	["1e2676ddc63fc2d991744f1d0e1160dd043b1f52"] = { biome = "meadow", ground = "grass" }, -- grass with a white chalk figure; figure: the chalk man
	["1f89d9089ff972b13bb14e805b9179eaf7f61978"] = { biome = "desert", ground = "rock" }, -- tan gravel
	["2482b77c45c6d33382fc1f839553f98319b9a9ea"] = { biome = "desert", ground = "rock" }, -- pale streaked sandy rock
	["24ced362f8671f4c58a28b43846614f0faa24bd1"] = { biome = "volcanic", ground = "soil" }, -- dark red earth
	["254a455a49b758851d998b578425fb78a9a72727"] = { biome = "beach", ground = "sand" }, -- pinkish fine sand, dotted
	["27be053b7c7db43ab35d13981e63e8e2b90f9400"] = { biome = "mountain", ground = "rock" }, -- brown streaked rock
	["2e6462f679aecd38d69af3ef227145ed63c7459d"] = { biome = "mountain", ground = "rock" }, -- dark rock with moss
	["2ef0f2e58825c2f744d392173b7b6f426dbf274a"] = { biome = "mountain", ground = "rock" }, -- dark grey-green rock
	["308496e997883ad7fc8f39ec6cd4371874ce40a4"] = { biome = "volcanic", ground = "rock" }, -- dark red-brown streaked rock
	["310038b8bcf79ce92e0a933c1089c07fc93c2fd6"] = { biome = "mountain", ground = "rock" }, -- grey-green stones
	["327a75ae6bfea615da773c421fc569b88d025ecf"] = { biome = "volcanic", ground = "rock" }, -- red and black, glowing patches; lava
	["3348582ff108ec00e5ecf419050c89fce9ceb33e"] = { biome = "snow", ground = "ice" }, -- pale blue ice
	["3423139a910ad325a743ff7b5c6b725c54fc8e56"] = { ground = "rock" }, -- grey-green flat paving; town paving (no biome)
	["36801de8d45bf6e1a604f6ef63d3ce73273d4346"] = { biome = "savanna", ground = "grass" }, -- yellow-green dry grass
	["377637043afb94a4b53e660b4824f50dd10fc840"] = { biome = "beach", ground = "sand" }, -- sand with blue-grey wet patches
	["3a24ac00578a58c23e3dff4454450e91e7a34011"] = { biome = "snow", ground = "ice" }, -- white swirled snow and ice
	["40f605f4b295bd93ba2a5df5248b9fbb33c16a1c"] = { biome = "savanna", ground = "soil" }, -- straw-tan earth with dry grass streaks
	["49d6b791e32bf421b45acb37b417a384318b1567"] = { biome = "meadow", ground = "soil" }, -- striped green crop field; crop field
	["4d406a39b4e26c1dc2e6f81124b4091c778b6338"] = { biome = "desert", ground = "rock" }, -- sandy rock
	["4d762495f0d59251e92465ac59fe8e93928a2cbf"] = { biome = "desert", ground = "rock" }, -- pink-orange streaked rock
	["507cd7dc59f28b08fc37e22f284c1ca3bada3479"] = { biome = "forest", ground = "grass" }, -- dark green mottled growth (heather, undergrowth)
	["58f10558a7ebb8631f5dc3eff69576ac263c0600"] = { biome = "savanna", ground = "grass" }, -- olive-brown dry grass
	["5d93aa627f31eb654ec1e29983d3584df51841cb"] = { biome = "mountain", ground = "rock" }, -- dark grey-green rock
	["607f10deef8027fc7aed3506f203d6c386e648f1"] = { biome = "desert", ground = "sand" }, -- sand
	["64390dd8d90819becf1abd1b6d9f116dc5f1333e"] = { ground = "mud" }, -- grey-brown mud; river mud (no biome)
	["70682ee03b466f5fb81d81a171326e65c186a7cc"] = { biome = "volcanic", ground = "rock" }, -- near-black swirled rock
	["71d54af06676f0a9931a8d154116135cd98c22db"] = { biome = "volcanic", ground = "soil" }, -- dark red-brown earth
	["74dc06568325ccca2418c49d8d63484e579a723a"] = { biome = "mountain", ground = "rock" }, -- purple-grey rock
	["77d6d70fa646f45e44ca2b2eb6c9d18e05e1dd93"] = { biome = "savanna", ground = "grass" }, -- olive-grey grass and sand mix
	["7905f021f353d930f2cec4f62cf9da10835c1731"] = { biome = "mountain", ground = "snow" }, -- snow over grey rock, patches
	["7aa153d416a77550b96b01a2b0d3907df3fdf304"] = { biome = "meadow", ground = "grass" }, -- light yellow-green grass
	["7d96a94a3012be98e2e3d69df7d44cfcec52f449"] = { biome = "desert", ground = "rock" }, -- orange cracked rock
	["83aa48d932f53a58beb071dd57f22ca06942d3ac"] = { biome = "volcanic", ground = "rock" }, -- near-black rock with purple
	["856e43686b2b9e17c777422ef886ed16cc1823e1"] = { biome = "desert", ground = "rock" }, -- red-brown streaked rock
	["857748a1414cf17356c9f4224a972e7e17619e5d"] = { biome = "mountain", ground = "rock" }, -- olive pebbles and small stones
	["87fa524f0c8af6ba7742d91dc99ff7d6335eaecb"] = { biome = "beach", ground = "sand" }, -- pale yellow sand
	["8874d6ba88a33654c03c9593076f3de455637d7e"] = { biome = "volcanic", ground = "soil" }, -- red-orange and dark green blotches
	["8c25e213b0f47b1f792c7938a29e2a78f8795680"] = { biome = "volcanic", ground = "soil" }, -- near-black earth
	["923d5b00b37c82d33894f62fbb6b2369104efb23"] = { biome = "mountain", ground = "rock" }, -- purple-grey rock
	["976e38d89c5850031b469dec564287f67c6b98e4"] = { biome = "mountain", ground = "rock" }, -- grey-green layered rock
	["a521ce4dfbbbcbe0dd27cddc86333e962effbaaa"] = { biome = "savanna", ground = "grass" }, -- brown-green scrub
	["a69bc28e4227c0439c7e6f6743a4c773ec55052a"] = { biome = "mountain", ground = "soil" }, -- dark brown pebbles (?)
	["a94ee1c4b75cece335148c06819e10aae8f8a84a"] = { biome = "desert", ground = "sand" }, -- pale sand with streaks
	["bb5abad748e32c17ddf02d4fd44ba75582721526"] = { biome = "desert", ground = "soil" }, -- earth with a labyrinth figure; figure: the labyrinth
	["bd4346ddf2d935dc1bb6d5b1f6aea3fade973edc"] = { biome = "mountain", ground = "rock" }, -- grey-green layered rock (a copy of u2's look)
	["bdf24ddc16efdf49cc9b7488f8f5e6c64e60487d"] = { biome = "volcanic", ground = "rock" }, -- purple-red cracked rock
	["bf7b415b5d4b6af6a03a120906ece8d8c1ada1f4"] = { biome = "snow", ground = "snow" }, -- clean white snow; written once: Snow_
	["bff3ad907b35bff4b0d54d8329f4c5a2449bcf92"] = { biome = "mountain", ground = "snow" }, -- snow over warm rock
	["c13631eb95b7b10d3cb0c44a261008bcf13d7497"] = { biome = "forest", ground = "rock" }, -- mossy rocks, green and brown
	["c44d4bde5bb1e54556c1e665b62f6cac0ab21e24"] = { biome = "desert", ground = "sand" }, -- pale sand with grass tufts
	["c787fa075f920c23d38e85c0ee22df352e148937"] = { biome = "beach", ground = "sand" }, -- grey-brown sand (river and lake shores) (?)
	["c9bd3ea297d0c53dfe3a83bd84a7c364c97aac17"] = { biome = "forest", ground = "grass" }, -- dark green scrub
	["cbd938e32ab9c2dd6684e10529e85396e6fa0544"] = { biome = "desert", ground = "sand" }, -- orange streaked sand
	["ccd58526339399f99599f7337330aa72d076d257"] = { biome = "desert", ground = "rock" }, -- tan rock
	["d0d17fe60adb7a3974f948a8d1c5bd487bcbd85c"] = { biome = "desert", ground = "rock" }, -- orange streaked rock
	["d427123f7c66c16dae8603e4ff62930bc059a68e"] = { biome = "volcanic", ground = "soil" }, -- flat grey ash; ash
	["d6eab1c0393d1667eae65c34a4fdf908ae984194"] = { biome = "savanna", ground = "grass" }, -- yellow-green dry grass
	["d7f7c0e2eb003d0097d563861a361853278c6142"] = { biome = "mountain", ground = "rock" }, -- near-black brown rock (?)
	["e8f36eb875bc8d9734cdfa15e82e6357a54b0b21"] = { biome = "meadow", ground = "mud" }, -- dark olive-brown wet growth (?)
	["edabb653c4bb8d35494be58ccc2ef06632c1e0a0"] = { biome = "desert", ground = "rock" }, -- tan cracked rocky ground, pebbles
	["edec91eb24f09654e2fe7afe49519799bf51e665"] = { biome = "forest", ground = "grass" }, -- green with dark patches
	["efa120cd9511a1c095bcfd6ae2e003ced38f2ae2"] = { biome = "volcanic", ground = "rock" }, -- near-black swirled rock
	["f346295ddd093f0d6f5c495f87d75bb4eef12e36"] = { biome = "mountain", ground = "rock" }, -- brown gravel, pebbly
	["f59f807ccade1045eb58bcb27e84e7975acb6776"] = { biome = "desert", ground = "sand" }, -- pale yellow sand
	["f98f01e2cb34e3675d903e11429dcaf4cce0af49"] = { biome = "desert", ground = "rock" }, -- brown layered rock
	["fb7c3b5c4193a68f1a57add2abf6b31f5c0639a9"] = { biome = "desert", ground = "rock" }, -- orange-red streaked rock
	["fe545b6241b3c8082eb44422be36da6662250a2b"] = { biome = "desert", ground = "sand" }, -- sand with dry scrub
}
