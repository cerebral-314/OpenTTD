/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ai_assistant_instance.cpp Implementation of AIAssistantInstance. */

#include "../stdafx.h"
#include "../company_base.h"
#include "../company_func.h"
#include "../error.h"
#include "ai_assistant_instance.hpp"
#include "ai_config.hpp"
#include "ai_info.hpp"
#include "../script/script_storage.hpp"
#include "../script/script_gui.h"
#include "../script/api/script_log.hpp"
#include "../script/script_cmd.h"

#include "table/strings.h"

#include "../safeguards.h"

AIAssistantInstance::AIAssistantInstance() :
	AIInstance()
{}

void AIAssistantInstance::Initialize(AIInfo *info)
{
	AIInstance::Initialize(info);

	/* Set flag directly on storage - cannot use ScriptObject::SetIsAIAssistant()
	 * because the ActiveInstance scope from Initialize() has already ended. */
	this->GetStorage().is_ai_assistant = true;
}

int AIAssistantInstance::GetSetting(const std::string &name)
{
	Company *c = Company::GetIfValid(_current_company);
	if (c != nullptr) {
		/* Assist mode virtual settings - not stored in config but on the Company struct. */
		if (name == "assist_mode") return c->ai_assistant_mode;
		if (name == "assist_request_pending") {
			if (c->ai_assistant_request.pending) {
				c->ai_assistant_request.pending = false; // read-once: auto-clear after AI reads it
				return 1;
			}
			return 0;
		}
		if (name == "assist_source_industry") return c->ai_assistant_request.source_industry;
		if (name == "assist_dest_industry") return c->ai_assistant_request.dest_industry;
		if (name == "assist_cargo") return c->ai_assistant_request.cargo;
		if (name == "assist_vehicle_type") return c->ai_assistant_request.vehicle_type;
		if (name == "assist_hub_industry") return c->ai_assistant_hub_industry;
		if (name == "assist_hub_pending") {
			if (c->ai_assistant_hub_pending) {
				c->ai_assistant_hub_pending = false; // read-once: auto-clear after AI reads it
				return 1;
			}
			return 0;
		}

		if (c->ai_assistant_config != nullptr) {
			return c->ai_assistant_config->GetSetting(name);
		}
	}
	return AIInstance::GetSetting(name);
}

void AIAssistantInstance::Died()
{
	ScriptInstance::Died();

	if (_game_mode == GM_MENU) return;
	if (_switch_mode != SM_NONE) return;

	ShowScriptDebugWindow(_current_company);

	const Company *c = Company::GetIfValid(_current_company);
	const AIInfo *info = (c != nullptr && c->ai_assistant_config != nullptr)
		? c->ai_assistant_config->GetInfo() : nullptr;
	if (info != nullptr) {
		ShowErrorMessage(GetEncodedString(STR_ERROR_AI_PLEASE_REPORT_CRASH), {}, WL_WARNING);
		if (!info->GetURL().empty()) {
			ScriptLog::Info("Please report the error to the following URL:");
			ScriptLog::Info(info->GetURL());
		}
	}
}

/**
 * DoCommand callback function for all commands executed by AI assistants.
 * Routes to ai_assistant_instance instead of ai_instance.
 * @param cmd cmd as given to DoCommandPInternal.
 * @param result The result of the command.
 * @param data Command data as given to Command<>::Post.
 * @param result_data Additional returned data from the command.
 */
static void CcAIAssistant(Commands cmd, const CommandCost &result, const CommandDataBuffer &data, CommandDataBuffer result_data)
{
	const Company *c = Company::GetIfValid(_current_company);
	if (c == nullptr || c->ai_assistant_instance == nullptr) return;

	if (c->ai_assistant_instance->DoCommandCallback(result, data, std::move(result_data), cmd)) {
		c->ai_assistant_instance->Continue();
	}
}

CommandCallbackData *AIAssistantInstance::GetDoCommandCallback()
{
	return &CcAI;
}
