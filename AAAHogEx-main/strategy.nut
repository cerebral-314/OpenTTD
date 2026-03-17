// PhaseStrategy: Phased automatic mode strategy
// Phase 0 (EARLY_PAX): Build passenger routes for quick income
// Phase 1 (INDUSTRY): Transition to scalable industry chains
// Phase 2 (GOODS_ENDGAME): Maximize goods cargo delivery

_phaseStrategyInstance <- null;

class PhaseStrategy {
	static PHASE_EARLY_PAX = 0;
	static PHASE_INDUSTRY = 1;
	static PHASE_GOODS_ENDGAME = 2;

	currentPhase = null;
	goodsCargo = null;
	scalableIndustryTypeCache = null;

	static function Get() {
		if(_phaseStrategyInstance == null) _phaseStrategyInstance = PhaseStrategy();
		return _phaseStrategyInstance;
	}

	constructor() {
		currentPhase = PHASE_EARLY_PAX;
		goodsCargo = null;
		scalableIndustryTypeCache = null;
	}

	function GetPhaseName() {
		switch(currentPhase) {
			case PHASE_EARLY_PAX: return "EARLY_PAX";
			case PHASE_INDUSTRY: return "INDUSTRY";
			case PHASE_GOODS_ENDGAME: return "GOODS_ENDGAME";
		}
		return "UNKNOWN";
	}

	// One-way phase transitions only (never go backwards)
	function UpdatePhase() {
		local prevPhase = currentPhase;

		if(currentPhase == PHASE_EARLY_PAX) {
			if(HogeAI.Get().IsRich() && Route.GetAllRoutes().len() >= 2) {
				currentPhase = PHASE_INDUSTRY;
			}
		}

		if(currentPhase == PHASE_INDUSTRY) {
			local gc = GetGoodsCargo();
			if(gc != null) {
				foreach(route in Route.GetAllRoutes()) {
					if(route.cargo == gc && !route.IsClosed()) {
						currentPhase = PHASE_GOODS_ENDGAME;
						break;
					}
				}
			}
		}

		if(currentPhase != prevPhase) {
			HgLog.Info("Phase transition: " + GetPhaseName());
		}
	}

	// Find the goods cargo (TE_GOODS town effect), cached
	function GetGoodsCargo() {
		if(goodsCargo != null) return goodsCargo;
		foreach(cargo, _ in AICargoList()) {
			if(AICargo.GetTownEffect(cargo) == AICargo.TE_GOODS) {
				goodsCargo = cargo;
				return goodsCargo;
			}
		}
		// Fallback: look for GOOD label
		foreach(cargo, _ in AICargoList()) {
			if(AICargo.GetCargoLabel(cargo) == "GOOD") {
				goodsCargo = cargo;
				return goodsCargo;
			}
		}
		return null;
	}

	// Score multiplier for cargo type based on current phase (100 = neutral)
	function GetCargoScoreMultiplier(cargo) {
		local isPaxMail = CargoUtils.IsPaxOrMail(cargo);
		local gc = GetGoodsCargo();
		local isGoods = (gc != null && cargo == gc);

		switch(currentPhase) {
			case PHASE_EARLY_PAX:
				if(isPaxMail) return 200;
				if(isGoods) return 75;
				return 50;
			case PHASE_INDUSTRY:
				if(isGoods) return 200;
				if(isPaxMail) return 75;
				if(FeedsGoodsProducer(cargo)) return 150;
				return 100;
			case PHASE_GOODS_ENDGAME:
				if(isGoods) return 250;
				if(isPaxMail) return 50;
				if(FeedsGoodsProducer(cargo)) return 200;
				return 100;
		}
		return 100;
	}

	// Score multiplier for accepting industry (scalable industries near corners get big boost)
	function GetIndustryScoreMultiplier(place) {
		if(currentPhase == PHASE_EARLY_PAX) return 100;
		if(!(place instanceof HgIndustry)) return 100;
		if(!place.IsScalableIndustry()) return 100;

		local baseBoost = (currentPhase == PHASE_INDUSTRY) ? 150 : 200;
		local cornerBoost = HogeAI.Get().GetCornerProximityBoost(place.GetLocation());
		return baseBoost * cornerBoost / 100;
	}

	// Check if a cargo feeds into a goods-producing industry (one hop)
	function FeedsGoodsProducer(cargo) {
		local gc = GetGoodsCargo();
		if(gc == null) return false;
		local acceptingIndustries = AIIndustryList_CargoAccepting(cargo);
		foreach(ind, _ in acceptingIndustries) {
			local indType = AIIndustry.GetIndustryType(ind);
			if(AIIndustryType.IsProcessingIndustry(indType)) {
				local produced = AIIndustryType.GetProducedCargo(indType);
				foreach(prodCargo, _ in produced) {
					if(prodCargo == gc) return true;
				}
			}
		}
		return false;
	}

	// Check if an industry type is scalable (processing + goods chain or multi-input)
	// Results cached by industry type ID
	function IsScalableIndustryType(industryType) {
		if(scalableIndustryTypeCache == null) {
			scalableIndustryTypeCache = {};
			BuildScalableIndustryCache();
		}
		return scalableIndustryTypeCache.rawin(industryType);
	}

	function BuildScalableIndustryCache() {
		local gc = GetGoodsCargo();
		foreach(indType, _ in AIIndustryTypeList()) {
			if(!AIIndustryType.IsProcessingIndustry(indType)) continue;

			local isScalable = false;

			// Check: produces goods cargo directly
			local produced = AIIndustryType.GetProducedCargo(indType);
			if(gc != null) {
				foreach(prodCargo, _ in produced) {
					if(prodCargo == gc) { isScalable = true; break; }
				}
			}

			// Check: accepts 3+ cargos (multi-input = scalable with supply chains)
			if(!isScalable) {
				local accepted = AIIndustryType.GetAcceptedCargo(indType);
				local acceptCount = 0;
				foreach(_, __ in accepted) acceptCount++;
				if(acceptCount >= 3) isScalable = true;
			}

			// Check: produces cargo that feeds a goods producer (one hop upstream)
			if(!isScalable && gc != null) {
				foreach(prodCargo, _ in produced) {
					if(FeedsGoodsProducer(prodCargo)) { isScalable = true; break; }
				}
			}

			if(isScalable) {
				scalableIndustryTypeCache.rawset(indType, true);
			}
		}
	}

	function SavePhase(table) {
		table.rawset("strategyPhase", currentPhase);
	}

	function LoadPhase(table) {
		if(table.rawin("strategyPhase")) {
			currentPhase = table.strategyPhase;
			HgLog.Info("Loaded strategy phase: " + GetPhaseName());
		}
	}
}
