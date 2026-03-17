/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ai_assistant.cpp Implementation of the AI Assistant system. */

#include "../stdafx.h"
#include "../core/backup_type.hpp"
#include "../company_base.h"
#include "../company_func.h"
#include "../network/network.h"
#include "../window_func.h"
#include "../framerate_type.h"
#include "../command_func.h"
#include "ai_scanner.hpp"
#include "ai_assistant_instance.hpp"
#include "ai_config.hpp"
#include "ai_info.hpp"
#include "ai.hpp"
#include "ai_assistant.hpp"

#include "../safeguards.h"

/* static */ uint AIAssistant::frame_counter = 0;

/* static */ void AIAssistant::Start(CompanyID company, const std::string &name, int version)
{
	/* Only start on valid human companies. */
	Company *c = Company::GetIfValid(company);
	if (c == nullptr) return;
	if (c->is_ai) return;

	/* Stop any existing assistant first. */
	if (c->ai_assistant_instance != nullptr) {
		Stop(company);
	}

	Backup<CompanyID> cur_company(_current_company, company);

	/* Find the requested AI. */
	AIInfo *info = AI::FindInfo(name, version, false);
	if (info == nullptr) {
		cur_company.Restore();
		return;
	}

	/* Create a config for this assistant. */
	c->ai_assistant_config = std::make_unique<AIConfig>();
	AIConfig *config = c->ai_assistant_config.get();
	config->Change(info->GetName(), info->GetVersion(), false);
	config->AnchorUnchangeableSettings();

	c->ai_assistant_info = info;
	c->ai_assistant_instance = std::make_unique<AIAssistantInstance>();
	c->ai_assistant_instance->Initialize(info);
	c->ai_assistant_active = true;

	cur_company.Restore();

	InvalidateWindowClassesData(WC_SCRIPT_DEBUG, -1);
}

/* static */ void AIAssistant::Stop(CompanyID company)
{
	Company *c = Company::GetIfValid(company);
	if (c == nullptr) return;

	Backup<CompanyID> cur_company(_current_company, company);

	c->ai_assistant_instance.reset();
	c->ai_assistant_info = nullptr;
	c->ai_assistant_config.reset();
	c->ai_assistant_active = false;

	cur_company.Restore();

	InvalidateWindowClassesData(WC_SCRIPT_DEBUG, -1);
}

/* static */ void AIAssistant::Pause(CompanyID company)
{
	if (_network_dedicated) return;

	Company *c = Company::GetIfValid(company);
	if (c == nullptr || c->ai_assistant_instance == nullptr) return;

	Backup<CompanyID> cur_company(_current_company, company);
	c->ai_assistant_instance->Pause();
	cur_company.Restore();
}

/* static */ void AIAssistant::Unpause(CompanyID company)
{
	Company *c = Company::GetIfValid(company);
	if (c == nullptr || c->ai_assistant_instance == nullptr) return;

	Backup<CompanyID> cur_company(_current_company, company);
	c->ai_assistant_instance->Unpause();
	cur_company.Restore();
}

/* static */ bool AIAssistant::IsPaused(CompanyID company)
{
	Company *c = Company::GetIfValid(company);
	if (c == nullptr || c->ai_assistant_instance == nullptr) return false;

	Backup<CompanyID> cur_company(_current_company, company);
	bool paused = c->ai_assistant_instance->IsPaused();
	cur_company.Restore();

	return paused;
}

/* static */ bool AIAssistant::IsActive(CompanyID company)
{
	const Company *c = Company::GetIfValid(company);
	return c != nullptr && !c->is_ai && c->ai_assistant_active && c->ai_assistant_instance != nullptr;
}

/* static */ void AIAssistant::GameLoop()
{
	/* AI assistant runs client-side so each player's computer handles their own assistant. */
	AIAssistant::frame_counter++;

	bool any_ran = false;
	Backup<CompanyID> cur_company(_current_company);
	for (const Company *c : Company::Iterate()) {
		if (!c->is_ai && c->ai_assistant_active && c->ai_assistant_instance != nullptr) {
			any_ran = true;
			cur_company.Change(c->index);
			c->ai_assistant_instance->GameLoop();
			/* Fast-forward through ops-limit and Sleep suspends, but
			 * NOT network waits — those must wait for the server. */
			for (int i = 0; i < 100 && !c->ai_assistant_instance->IsDead(); i++) {
				if (c->ai_assistant_instance->IsSuspendedForNetwork()) c->ai_assistant_instance->Continue();
				c->ai_assistant_instance->GameLoop();
			}
			/* Occasionally collect garbage. */
			if ((AIAssistant::frame_counter & 255) == 0 && (CompanyID)GB(AIAssistant::frame_counter, 8, 4) == c->index) {
				c->ai_assistant_instance->CollectGarbage();
			}
		}
	}
	cur_company.Restore();

	/* Refresh the AI assistant GUI so new log entries are visible. */
	if (any_ran) SetWindowClassesDirty(WC_AI_ASSISTANT);
}

/* static */ bool AIAssistant::IsCommandAllowed(CompanyID company, Commands cmd)
{
	const Company *c = Company::GetIfValid(company);
	if (c == nullptr) return false;

	CommandType type = GetCommandType(cmd);
	uint8_t type_idx = static_cast<uint8_t>(type);

	/* Only filter categories 0-5 (the ones we have bits for). */
	if (type_idx > 5) return true;

	return (c->ai_assistant_allowed_categories & (1 << type_idx)) != 0;
}

/* static */ void AIAssistant::SetAllowedCategories(CompanyID company, uint16_t categories)
{
	Company *c = Company::GetIfValid(company);
	if (c == nullptr) return;

	c->ai_assistant_allowed_categories = categories;
}

/* static */ uint16_t AIAssistant::GetAllowedCategories(CompanyID company)
{
	const Company *c = Company::GetIfValid(company);
	if (c == nullptr) return 0;

	return c->ai_assistant_allowed_categories;
}

/* static */ void AIAssistant::StopAll()
{
	if (Company::GetPoolSize() == 0) return;

	for (const Company *c : Company::Iterate()) {
		if (c->ai_assistant_instance != nullptr) AIAssistant::Stop(c->index);
	}
}

/* static */ void AIAssistant::Save(CompanyID company)
{
	Company *c = Company::GetIfValid(company);
	if (c != nullptr && c->ai_assistant_instance != nullptr) {
		Backup<CompanyID> cur_company(_current_company, company);
		c->ai_assistant_instance->Save();
		cur_company.Restore();
		return;
	}

	AIInstance::SaveEmpty();
}

/* static */ void AIAssistant::NewEvent(CompanyID company, ScriptEvent *event)
{
	ScriptObjectRef counter(event);

	const Company *c = Company::GetIfValid(company);
	if (c == nullptr || !c->ai_assistant_active || c->ai_assistant_instance == nullptr) return;

	Backup<CompanyID> cur_company(_current_company, company);
	c->ai_assistant_instance->InsertEvent(event);
	cur_company.Restore();
}
