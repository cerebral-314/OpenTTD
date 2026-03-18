
class VehicleDoctor {
	static lastDiagDate = {};       // route -> date (7-day cooldown)
	static failureCount = {};       // route -> {count, firstFailDate}
	static MAX_FAILURES = 3;
	static FAILURE_WINDOW_DAYS = 60;
	static COOLDOWN_DAYS = 7;

	static function DiagnoseAndFix(vehicle, route) {
		local vehicleType = AIVehicle.GetVehicleType(vehicle);

		// Air vehicles fly point-to-point, skip diagnosis
		if(vehicleType == AIVehicle.VT_AIR) {
			return false;
		}

		// Cooldown check
		if(VehicleDoctor.lastDiagDate.rawin(route)
				&& VehicleDoctor.lastDiagDate.rawget(route) + VehicleDoctor.COOLDOWN_DAYS > AIDate.GetCurrentDate()) {
			HgLog.Info("VehicleDoctor: Cooldown active for route "+route);
			return false;
		}

		local tiles = VehicleDoctor.GetPathTiles(vehicle, route, vehicleType);
		if(tiles == null || tiles.len() < 2) {
			HgLog.Warning("VehicleDoctor: No path tiles available for route "+route);
			return false;
		}

		local vehicleTile = AIVehicle.GetLocation(vehicle);
		local result = VehicleDoctor.FindAndFixBreak(vehicle, tiles, vehicleType, route, vehicleTile);

		VehicleDoctor.lastDiagDate.rawset(route, AIDate.GetCurrentDate());

		if(result) {
			HgLog.Info("VehicleDoctor: Fix applied successfully for route "+route);
			VehicleDoctor.ResetFailure(route);
			return true;
		}

		HgLog.Warning("VehicleDoctor: Could not fix issue for route "+route);
		return false;
	}

	static function RecordFailure(route) {
		local now = AIDate.GetCurrentDate();
		if(VehicleDoctor.failureCount.rawin(route)) {
			local entry = VehicleDoctor.failureCount.rawget(route);
			if(now - entry.firstDate > VehicleDoctor.FAILURE_WINDOW_DAYS) {
				// Window expired, start fresh
				entry.count = 1;
				entry.firstDate = now;
			} else {
				entry.count++;
			}
		} else {
			VehicleDoctor.failureCount.rawset(route, {count = 1, firstDate = now});
		}
	}

	static function ShouldNukeRoute(route) {
		if(!VehicleDoctor.failureCount.rawin(route)) {
			return false;
		}
		local entry = VehicleDoctor.failureCount.rawget(route);
		return entry.count >= VehicleDoctor.MAX_FAILURES;
	}

	static function ResetFailure(route) {
		if(VehicleDoctor.failureCount.rawin(route)) {
			VehicleDoctor.failureCount.rawdelete(route);
		}
	}

	static function NukeRoute(route) {
		HgLog.Warning("VehicleDoctor: NUKING route (too many failures) "+route);
		route.Remove();
	}

	// Extract ordered path tiles for a route, oriented from vehicle toward destination
	static function GetPathTiles(vehicle, route, vehicleType) {
		local tiles = [];

		if(route instanceof RoadRoute) {
			tiles = route.usedTiles;
		} else if(route instanceof WaterRoute) {
			// Water routes share a static usedTiles table; collect all known tiles
			// The FindAndFixBreak method will walk from vehicle location anyway
			foreach(tile, _ in WaterRoute.usedTiles) {
				tiles.push(tile);
			}
		} else if(route instanceof TrainRoute) {
			// Collect tiles from pathSrcToDest and pathDestToSrc
			if(route.pathSrcToDest != null && route.pathSrcToDest.array_ != null) {
				tiles.extend(route.pathSrcToDest.array_);
			}
			if(route.pathDestToSrc != null && route.pathDestToSrc.array_ != null) {
				foreach(tile in route.pathDestToSrc.array_) {
					if(ArrayUtils.Find(tiles, tile) == null) {
						tiles.push(tile);
					}
				}
			}
		}

		if(tiles.len() == 0) {
			return null;
		}

		return tiles;
	}

	// Walk from vehicle location along tiles toward destination, find the first break
	static function FindAndFixBreak(vehicle, tiles, vehicleType, route, vehicleTile) {
		local dest = AIOrder.GetOrderDestination(vehicle, AIOrder.ORDER_CURRENT);
		local execMode = AIExecMode();

		// For road routes, tiles are in path order. Walk them looking for connectivity breaks.
		if(vehicleType == AIVehicle.VT_ROAD) {
			return VehicleDoctor.CheckRoadPath(tiles, route);
		} else if(vehicleType == AIVehicle.VT_RAIL) {
			return VehicleDoctor.CheckRailPath(tiles, route);
		} else if(vehicleType == AIVehicle.VT_WATER) {
			return VehicleDoctor.CheckWaterPath(tiles, vehicleTile, dest, route);
		}

		return false;
	}

	// Check road path for breaks and fix them
	static function CheckRoadPath(tiles, route) {
		if(tiles.len() < 2) return false;

		local roadType = route.roadType;
		AIRoad.SetCurrentRoadType(roadType);

		for(local i = 0; i < tiles.len() - 1; i++) {
			local t1 = tiles[i];
			local t2 = tiles[i + 1];
			local dist = AIMap.DistanceManhattan(t1, t2);

			if(dist == 1) {
				// Adjacent tiles - check road connectivity
				if(!AIRoad.AreRoadTilesConnected(t1, t2)) {
					HgLog.Warning("VehicleDoctor: Missing road segment at "+HgTile(t1)+" -> "+HgTile(t2));
					return VehicleDoctor.FixMissingRoad(t1, t2);
				}
			} else if(dist > 1) {
				// Gap in path - likely a destroyed bridge or tunnel
				if(!AIBridge.IsBridgeTile(t1) && !AITunnel.IsTunnelTile(t1)) {
					HgLog.Warning("VehicleDoctor: Missing bridge/tunnel at "+HgTile(t1)+" -> "+HgTile(t2)+" dist:"+dist);
					return VehicleDoctor.FixMissingBridge(t1, t2, AIVehicle.VT_ROAD);
				}
			}
		}

		// Check for height mismatches on adjacent tiles
		for(local i = 0; i < tiles.len() - 1; i++) {
			local t1 = tiles[i];
			local t2 = tiles[i + 1];
			local dist = AIMap.DistanceManhattan(t1, t2);

			if(dist == 1) {
				local h1 = AITile.GetMaxHeight(t1);
				local h2 = AITile.GetMaxHeight(t2);
				if(abs(h1 - h2) > 1 && !AIBridge.IsBridgeTile(t1) && !AITunnel.IsTunnelTile(t1)) {
					HgLog.Warning("VehicleDoctor: Height mismatch at "+HgTile(t1)+" (h="+h1+") -> "+HgTile(t2)+" (h="+h2+")");
					return VehicleDoctor.FixHeightMismatch(t1, t2, h1, h2);
				}
			}
		}

		// Check for water tiles that appeared on the path
		for(local i = 0; i < tiles.len(); i++) {
			if(AITile.IsWaterTile(tiles[i]) && !AIBridge.IsBridgeTile(tiles[i])) {
				HgLog.Warning("VehicleDoctor: Water on road path at "+HgTile(tiles[i]));
				// Find the span of water tiles
				local waterStart = i > 0 ? tiles[i - 1] : tiles[i];
				local waterEnd = tiles[i];
				for(local j = i; j < tiles.len(); j++) {
					if(!AITile.IsWaterTile(tiles[j])) {
						waterEnd = tiles[j];
						break;
					}
					if(j == tiles.len() - 1) {
						waterEnd = tiles[j];
					}
				}
				return VehicleDoctor.FixMissingBridge(waterStart, waterEnd, AIVehicle.VT_ROAD);
			}
		}

		// Check for blocked tiles
		for(local i = 0; i < tiles.len(); i++) {
			local t = tiles[i];
			if(!AITile.IsBuildable(t) && !AIRoad.IsRoadTile(t) && !AIBridge.IsBridgeTile(t)
					&& !AITunnel.IsTunnelTile(t) && !AIRoad.IsRoadStationTile(t) && !AIRoad.IsRoadDepotTile(t)) {
				if(AICompany.IsMine(AITile.GetOwner(t))) {
					HgLog.Warning("VehicleDoctor: Blocked tile (owned) at "+HgTile(t));
					return VehicleDoctor.FixBlockedTile(t);
				}
			}
		}

		return false;
	}

	// Check rail path for breaks and fix them
	static function CheckRailPath(tiles, route) {
		if(tiles.len() < 2) return false;

		for(local i = 0; i < tiles.len() - 1; i++) {
			local t1 = tiles[i];
			local t2 = tiles[i + 1];
			local dist = AIMap.DistanceManhattan(t1, t2);

			if(dist == 1) {
				// Adjacent tiles - check rail connectivity
				if(AIRail.IsRailTile(t1) && !AIRail.AreTilesConnected(t1, t2, t2 + (t2 - t1))) {
					// Rail tile exists but connection is broken
					if(!AIRail.IsRailTile(t2) && !AIRail.IsRailStationTile(t2) && !AIRail.IsRailDepotTile(t2)
							&& !AIBridge.IsBridgeTile(t2) && !AITunnel.IsTunnelTile(t2)) {
						HgLog.Warning("VehicleDoctor: Missing rail at "+HgTile(t2));
						return VehicleDoctor.FixMissingRail(t1, t2, tiles, i);
					}
				}
			} else if(dist > 1) {
				// Gap - likely destroyed bridge/tunnel
				if(!AIBridge.IsBridgeTile(t1) && !AITunnel.IsTunnelTile(t1)) {
					HgLog.Warning("VehicleDoctor: Missing rail bridge/tunnel at "+HgTile(t1)+" -> "+HgTile(t2));
					return VehicleDoctor.FixMissingBridge(t1, t2, AIVehicle.VT_RAIL);
				}
			}
		}

		// Check height mismatches
		for(local i = 0; i < tiles.len() - 1; i++) {
			local t1 = tiles[i];
			local t2 = tiles[i + 1];
			local dist = AIMap.DistanceManhattan(t1, t2);

			if(dist == 1) {
				local h1 = AITile.GetMaxHeight(t1);
				local h2 = AITile.GetMaxHeight(t2);
				if(abs(h1 - h2) > 1 && !AIBridge.IsBridgeTile(t1) && !AITunnel.IsTunnelTile(t1)) {
					HgLog.Warning("VehicleDoctor: Rail height mismatch at "+HgTile(t1)+" -> "+HgTile(t2));
					return VehicleDoctor.FixHeightMismatch(t1, t2, h1, h2);
				}
			}
		}

		return false;
	}

	// Check water path for breaks (missing canals, buoys)
	static function CheckWaterPath(tiles, vehicleTile, dest, route) {
		// For water, the main issues are destroyed canals or locks
		// Sort tiles by distance to vehicle to check nearest first
		local sortedTiles = [];
		foreach(tile in tiles) {
			sortedTiles.push(tile);
		}
		sortedTiles.sort(function(a, b):(vehicleTile) {
			return AIMap.DistanceManhattan(a, vehicleTile) - AIMap.DistanceManhattan(b, vehicleTile);
		});

		foreach(tile in sortedTiles) {
			if(AIMarine.IsCanalTile(tile)) {
				continue; // Canal still exists
			}
			if(AITile.IsWaterTile(tile)) {
				continue; // Natural water, fine
			}
			if(AIMarine.IsLockTile(tile) || AIMarine.IsBuoyTile(tile) || AIMarine.IsDockTile(tile)) {
				continue; // Infrastructure exists
			}
			// This tile was part of the water path but is no longer water/canal
			if(!AITile.IsWaterTile(tile) && !AIMarine.IsCanalTile(tile)) {
				HgLog.Warning("VehicleDoctor: Missing canal/water at "+HgTile(tile));
				return VehicleDoctor.FixMissingCanal(tile);
			}
		}

		return false;
	}

	// --- Fix Functions ---

	static function FixMissingRoad(t1, t2) {
		HgLog.Info("VehicleDoctor: Attempting to rebuild road "+HgTile(t1)+" -> "+HgTile(t2));
		if(BuildUtils.BuildRoadSafe(t1, t2)) {
			HgLog.Info("VehicleDoctor: Road rebuilt successfully");
			return true;
		}
		// Road build failed, try demolishing the target tile first if we own it
		if(AICompany.IsMine(AITile.GetOwner(t2))) {
			HgLog.Info("VehicleDoctor: Trying demolish then rebuild at "+HgTile(t2));
			if(BuildUtils.DemolishTileSafe(t2)) {
				if(BuildUtils.BuildRoadSafe(t1, t2)) {
					HgLog.Info("VehicleDoctor: Road rebuilt after demolish");
					return true;
				}
			}
		}
		HgLog.Warning("VehicleDoctor: Failed to rebuild road "+HgTile(t1)+" -> "+HgTile(t2));
		return false;
	}

	static function FixMissingRail(t1, t2, tiles, index) {
		// Determine the rail track direction from surrounding tiles
		local prevTile = index > 0 ? tiles[index - 1] : t1;
		local nextTile = index + 2 < tiles.len() ? tiles[index + 2] : t2;

		// Try to determine correct track type from tile geometry
		local dx = AIMap.GetTileX(t2) - AIMap.GetTileX(t1);
		local dy = AIMap.GetTileY(t2) - AIMap.GetTileY(t1);

		local track = null;
		if(dx == 1 && dy == 0) track = AIRail.RAILTRACK_NE_SW;
		else if(dx == -1 && dy == 0) track = AIRail.RAILTRACK_NE_SW;
		else if(dx == 0 && dy == 1) track = AIRail.RAILTRACK_NW_SE;
		else if(dx == 0 && dy == -1) track = AIRail.RAILTRACK_NW_SE;

		if(track == null) {
			HgLog.Warning("VehicleDoctor: Cannot determine rail track direction");
			return false;
		}

		HgLog.Info("VehicleDoctor: Attempting to rebuild rail at "+HgTile(t2)+" track:"+track);
		if(BuildUtils.BuildRailTrackSafe(t2, track)) {
			HgLog.Info("VehicleDoctor: Rail rebuilt successfully");
			return true;
		}
		HgLog.Warning("VehicleDoctor: Failed to rebuild rail at "+HgTile(t2));
		return false;
	}

	static function FixMissingBridge(startTile, endTile, vehicleType) {
		local length = AIMap.DistanceManhattan(startTile, endTile) + 1;
		if(length < 2) {
			HgLog.Warning("VehicleDoctor: Bridge too short");
			return false;
		}
		if(length > 20) {
			HgLog.Warning("VehicleDoctor: Bridge too long ("+length+")");
			return false;
		}

		// Check that bridge ends are at the same height
		local h1 = AITile.GetMaxHeight(startTile);
		local h2 = AITile.GetMaxHeight(endTile);
		if(h1 != h2) {
			HgLog.Warning("VehicleDoctor: Bridge endpoints at different heights ("+h1+" vs "+h2+"), attempting to level");
			if(!VehicleDoctor.FixHeightMismatch(startTile, endTile, h1, h2)) {
				return false;
			}
		}

		local bridgeType = VehicleDoctor.ChooseBridge(length);
		if(bridgeType == null) {
			HgLog.Warning("VehicleDoctor: No suitable bridge type found for length "+length);
			return false;
		}

		HgLog.Info("VehicleDoctor: Attempting to build bridge type:"+bridgeType+" from "+HgTile(startTile)+" to "+HgTile(endTile));
		if(BuildUtils.BuildBridgeSafe(vehicleType, bridgeType, startTile, endTile)) {
			HgLog.Info("VehicleDoctor: Bridge built successfully");
			return true;
		}

		// Try with tunnel instead
		HgLog.Info("VehicleDoctor: Bridge failed, trying tunnel at "+HgTile(startTile));
		if(BuildUtils.BuildTunnelSafe(vehicleType, startTile)) {
			HgLog.Info("VehicleDoctor: Tunnel built successfully");
			return true;
		}

		HgLog.Warning("VehicleDoctor: Failed to build bridge or tunnel");
		return false;
	}

	static function FixHeightMismatch(t1, t2, h1, h2) {
		// Try to bring tiles to the same height by raising or lowering
		if(h1 > h2) {
			// Try raising t2
			HgLog.Info("VehicleDoctor: Raising tile "+HgTile(t2)+" from "+h2+" toward "+h1);
			local raised = false;
			for(local attempt = 0; attempt < (h1 - h2) && attempt < 3; attempt++) {
				if(!BuildUtils.RaiseTileSafe(t2, AITile.GetSlope(t2))) {
					break;
				}
				raised = true;
			}
			if(raised) return true;

			// Try lowering t1 instead
			HgLog.Info("VehicleDoctor: Lowering tile "+HgTile(t1)+" from "+h1+" toward "+h2);
			for(local attempt = 0; attempt < (h1 - h2) && attempt < 3; attempt++) {
				if(!BuildUtils.LowerTileSafe(t1, AITile.GetSlope(t1))) {
					break;
				}
				return true;
			}
		} else {
			// h2 > h1 - try raising t1
			HgLog.Info("VehicleDoctor: Raising tile "+HgTile(t1)+" from "+h1+" toward "+h2);
			local raised = false;
			for(local attempt = 0; attempt < (h2 - h1) && attempt < 3; attempt++) {
				if(!BuildUtils.RaiseTileSafe(t1, AITile.GetSlope(t1))) {
					break;
				}
				raised = true;
			}
			if(raised) return true;

			// Try lowering t2 instead
			HgLog.Info("VehicleDoctor: Lowering tile "+HgTile(t2)+" from "+h2+" toward "+h1);
			for(local attempt = 0; attempt < (h2 - h1) && attempt < 3; attempt++) {
				if(!BuildUtils.LowerTileSafe(t2, AITile.GetSlope(t2))) {
					break;
				}
				return true;
			}
		}
		return false;
	}

	static function FixBlockedTile(tile) {
		HgLog.Info("VehicleDoctor: Attempting to demolish blocked tile "+HgTile(tile));
		if(BuildUtils.DemolishTileSafe(tile)) {
			HgLog.Info("VehicleDoctor: Blocked tile cleared");
			return true;
		}
		HgLog.Warning("VehicleDoctor: Failed to clear blocked tile "+HgTile(tile));
		return false;
	}

	static function FixMissingCanal(tile) {
		HgLog.Info("VehicleDoctor: Attempting to rebuild canal at "+HgTile(tile));
		local result = BuildUtils.WaitForMoney(function():(tile) {
			return AIMarine.BuildCanal(tile);
		});
		if(result) {
			HgLog.Info("VehicleDoctor: Canal rebuilt successfully");
			return true;
		}
		HgLog.Warning("VehicleDoctor: Failed to rebuild canal at "+HgTile(tile));
		return false;
	}

	// Choose the best bridge type for a given length
	static function ChooseBridge(length) {
		local bridgeList = AIBridgeList_Length(length);
		if(bridgeList.IsEmpty()) {
			return null;
		}
		// Sort by max speed descending
		bridgeList.Valuate(AIBridge.GetMaxSpeed);
		bridgeList.Sort(AIList.SORT_BY_VALUE, AIList.SORT_DESCENDING);
		return bridgeList.Begin();
	}
}
