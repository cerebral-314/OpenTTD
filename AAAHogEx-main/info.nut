class HogeAI extends AIInfo {

   function GetAuthor()      { return "Rei Ishibashi"; }
   function GetName()        { return "Company"; }
   function GetDescription() { return "Company is a highly profitable AI that offers a fun and challenging experience even for experienced players. It supports various types of transportation, including trains, trams, cars, trucks, ships, and airplanes. It is also compatible with most major mods. For a beginner-friendly setup guide, please visit the website below."; }
   function GetVersion()     { return 115; } // main.nutも変更必要
   function MinVersionToLoad() { return 105; }
   function GetDate()        { return "2025-06-15"; }
   function CreateInstance() { return "HogeAI"; }
   function GetShortName()   { return "HOGE"; }
   function GetAPIVersion()    { return "14"; }
   
   function GetSettings() {
		AddSetting({name = "usable_cargos",
			description = "Types of cargo usable", 
			//default_value = 3,
			easy_value = 3, 
			medium_value = 3, 
			hard_value = 3, 
			custom_value = 3, 
			min_value = 1, 
			max_value = 3,
			flags = CONFIG_INGAME});			

		AddLabels("usable_cargos",
			{_1 = "Pax and mail only", _2="Freight only", _3="All"});


		AddSetting({name = "disable_veh_train",
			description = "Disable trains", 
			//default_value = 0,
			easy_value = 0, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		AddSetting({name = "disable_veh_roadveh",
			description = "Disable road vehicles", 
			//default_value = 0,
			easy_value = 0, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});
			
		AddSetting({name = "disable_veh_tram",
			description = "Disable trams", 
			//default_value = 0,
			easy_value = 0, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});
			
		AddSetting({name = "disable_veh_ship",
			description = "Disable ships", 
			//default_value = 0,
			easy_value = 0, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});
			
		AddSetting({name = "disable_veh_aircraft",
			description = "Disable aircrafts", 
			//default_value = 0,
			easy_value = 0, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});


		AddSetting({name = "Avoid removing water",
			description = "Avoid removing water (To prevent this AI from blocking the path of other players'ships)", 
			//default_value = 1,
			easy_value = 1, 
			medium_value = 1, 
			hard_value = 0, 
			custom_value = 1, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		AddSetting({name = "IsAvoidSecondaryIndustryStealing",
			description = "Avoid secondary industry stealing",
			//default_value = 0,
			easy_value = 1, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});


		AddSetting({name = "IsAvoidExtendCoverageAreaInTowns",
			description = "Avoid joining stations solely to extend coverage area in towns", 
			//default_value = 0,
			easy_value = 1, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		AddSetting({name = "IsPreferReusingExistingRoads",
			description = "Prefer reusing existing roads. Before building new roads, the AI checks whether existing roads can be used. This helps prevent the map from becoming cluttered with too many roads.", 
			//default_value = 0,
			easy_value = 1, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});
			
		AddSetting({name = "IsForceToHandleFright",
			description = "Force to start handling the freight, once the funds are stabilized (To prevent this AI from sometimes only dealing with passengers and mails as a result of profit-first calculations)", 
			//default_value = 0,
			easy_value = 1, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		AddSetting({name = "disable_prefixed_station_name",
			description = "Disable prefixed station names", 
			//default_value = 0,
			easy_value = 0, 
			medium_value = 0, 
			hard_value = 0, 
			custom_value = 0, 
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

				 
		AddSetting({name = "IsDebug",
			description = "Debug",
			//default_value = 0,
			easy_value = 0,
			medium_value = 0,
			hard_value = 0,
			custom_value = 0,
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		// --- [Infrastructure] Settings ---

		AddSetting({name = "infra_min_platform_length",
			description = "[Infrastructure] Min train platform length",
			easy_value = 4, medium_value = 4, hard_value = 4, custom_value = 4,
			min_value = 2, max_value = 64,
			flags = CONFIG_INGAME});

		AddSetting({name = "infra_max_platform_num",
			description = "[Infrastructure] Max platform count (tracks)",
			easy_value = 3, medium_value = 3, hard_value = 3, custom_value = 3,
			min_value = 1, max_value = 64,
			flags = CONFIG_INGAME});

		AddSetting({name = "infra_station_upgrade",
			description = "[Infrastructure] Auto-upgrade stations when production grows",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		// --- [Trains] Settings ---

		AddSetting({name = "train_route_priority",
			description = "[Trains] Route priority weighting (higher = preferred)",
			easy_value = 3, medium_value = 3, hard_value = 3, custom_value = 3,
			min_value = 1, max_value = 10,
			flags = CONFIG_INGAME});

		AddSetting({name = "train_vehicles_per_route",
			description = "[Trains] Max vehicles per train route",
			easy_value = 10, medium_value = 10, hard_value = 10, custom_value = 10,
			min_value = 1, max_value = 50,
			flags = CONFIG_INGAME});

		// --- [Ships] Settings ---

		AddSetting({name = "ship_route_priority",
			description = "[Ships] Route priority weighting (higher = preferred)",
			easy_value = 5, medium_value = 5, hard_value = 5, custom_value = 5,
			min_value = 1, max_value = 10,
			flags = CONFIG_INGAME});

		AddSetting({name = "ship_vehicles_per_route",
			description = "[Ships] Max vehicles per water route",
			easy_value = 20, medium_value = 20, hard_value = 20, custom_value = 20,
			min_value = 1, max_value = 50,
			flags = CONFIG_INGAME});

		AddSetting({name = "ship_aggressiveness",
			description = "[Ships] Aggressiveness level",
			easy_value = 3, medium_value = 3, hard_value = 3, custom_value = 3,
			min_value = 1, max_value = 3,
			flags = CONFIG_INGAME});

		AddLabels("ship_aggressiveness",
			{_1 = "Conservative", _2 = "Normal", _3 = "Aggressive"});

		// --- [Ground] Settings ---

		AddSetting({name = "road_route_priority",
			description = "[Ground] Route priority weighting (higher = preferred)",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			min_value = 1, max_value = 10,
			flags = CONFIG_INGAME});

		AddSetting({name = "road_vehicles_per_route",
			description = "[Ground] Max vehicles per road route",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			min_value = 1, max_value = 10,
			flags = CONFIG_INGAME});

		// --- [Air] Settings ---

		AddSetting({name = "air_route_priority",
			description = "[Air] Route priority weighting (higher = preferred)",
			easy_value = 2, medium_value = 2, hard_value = 2, custom_value = 2,
			min_value = 1, max_value = 10,
			flags = CONFIG_INGAME});

		AddSetting({name = "air_vehicles_per_route",
			description = "[Air] Max vehicles per air route",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			min_value = 1, max_value = 10,
			flags = CONFIG_INGAME});

		// --- [Routing] Settings ---

		AddSetting({name = "routing_cardinal_cost",
			description = "[Routing] Cardinal (N/S/E/W) tile cost",
			easy_value = 150, medium_value = 150, hard_value = 150, custom_value = 150,
			min_value = 50, max_value = 300,
			flags = CONFIG_INGAME});

		AddSetting({name = "routing_diagonal_cost",
			description = "[Routing] Diagonal tile cost",
			easy_value = 40, medium_value = 40, hard_value = 40, custom_value = 40,
			min_value = 20, max_value = 100,
			flags = CONFIG_INGAME});

		AddSetting({name = "routing_turn_cost",
			description = "[Routing] Turn penalty cost",
			easy_value = 300, medium_value = 300, hard_value = 300, custom_value = 300,
			min_value = 50, max_value = 1000,
			flags = CONFIG_INGAME});

		AddSetting({name = "routing_slope_cost",
			description = "[Routing] Slope penalty cost",
			easy_value = 100, medium_value = 100, hard_value = 100, custom_value = 100,
			min_value = 0, max_value = 500,
			flags = CONFIG_INGAME});

		// --- [Trains] Advanced Settings ---

		AddSetting({name = "infra_max_train_length",
			description = "[Infrastructure] Force max train/station length from game settings",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		AddSetting({name = "train_physics_formula",
			description = "[Trains] Use physics-based wagon count (HP/weight formula)",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		AddSetting({name = "train_min_hp_per_ton",
			description = "[Trains] Minimum HP/ton ratio (0=disabled)",
			easy_value = 3, medium_value = 3, hard_value = 3, custom_value = 3,
			min_value = 0, max_value = 20,
			flags = CONFIG_INGAME});

		AddSetting({name = "train_max_route_distance",
			description = "[Trains] Max route distance for pre-scoring (0=unlimited)",
			easy_value = 0, medium_value = 0, hard_value = 0, custom_value = 0,
			min_value = 0, max_value = 5000,
			step_size = 50,
			flags = CONFIG_INGAME});

		// --- [Ships] Advanced Settings ---

		AddSetting({name = "ship_production_select",
			description = "[Ships] Production-driven ship selection (lowest running cost)",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		// --- [Water] Advanced Settings ---

		AddSetting({name = "infra_water_dig_limit",
			description = "[Infrastructure] Water path dig limit (tiles)",
			easy_value = 100, medium_value = 100, hard_value = 100, custom_value = 100,
			min_value = 10, max_value = 500,
			step_size = 10,
			flags = CONFIG_INGAME});

		AddSetting({name = "infra_water_dig_height",
			description = "[Infrastructure] Max terrain height to enter dig mode",
			easy_value = 2, medium_value = 2, hard_value = 2, custom_value = 2,
			min_value = 1, max_value = 5,
			flags = CONFIG_INGAME});

		// --- [Behavior] Advanced Settings ---

		AddSetting({name = "IsPreferIronWorks",
			description = "Prefer Iron Works hub strategy (FIRS)",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});

		AddSetting({name = "IsAutoPhaseStrategy",
			description = "Phased strategy: passengers first, then industry chains targeting Goods",
			easy_value = 1, medium_value = 1, hard_value = 1, custom_value = 1,
			flags = AICONFIG_BOOLEAN + CONFIG_INGAME});
	}
 }
 
 RegisterAI(HogeAI());
