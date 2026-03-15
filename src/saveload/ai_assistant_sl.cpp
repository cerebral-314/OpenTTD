/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ai_assistant_sl.cpp Handles the saveload part of the AI Assistants. */

#include "../stdafx.h"
#include "../debug.h"

#include "saveload.h"

#include "../company_base.h"
#include "../string_func.h"

#include "../ai/ai.hpp"
#include "../ai/ai_assistant.hpp"
#include "../ai/ai_config.hpp"
#include "../network/network.h"
#include "../ai/ai_instance.hpp"

#include "../safeguards.h"

static std::string _aia_saveload_name;
static int         _aia_saveload_version;
static std::string _aia_saveload_settings;
static bool        _aia_saveload_active;
static uint16_t    _aia_saveload_categories;

static const SaveLoad _aia_desc[] = {
	SLEG_SSTR("name",       _aia_saveload_name,        SLE_STR),
	SLEG_SSTR("settings",   _aia_saveload_settings,    SLE_STR),
	 SLEG_VAR("version",    _aia_saveload_version,  SLE_UINT32),
	 SLEG_VAR("active",     _aia_saveload_active,     SLE_BOOL),
	 SLEG_VAR("categories", _aia_saveload_categories, SLE_UINT16),
};

static void SaveReal_AIAS(int arg)
{
	CompanyID index = static_cast<CompanyID>(arg);
	const Company *c = Company::GetIfValid(index);

	if (c != nullptr && c->ai_assistant_active && c->ai_assistant_config != nullptr) {
		_aia_saveload_name = c->ai_assistant_config->GetName();
		_aia_saveload_version = c->ai_assistant_config->GetVersion();
		_aia_saveload_settings = c->ai_assistant_config->SettingsToString();
		_aia_saveload_active = c->ai_assistant_active;
		_aia_saveload_categories = c->ai_assistant_allowed_categories;
	} else {
		_aia_saveload_name.clear();
		_aia_saveload_version = -1;
		_aia_saveload_settings.clear();
		_aia_saveload_active = false;
		_aia_saveload_categories = AIAC_ALL;
	}

	SlObject(nullptr, _aia_desc);

	if (c != nullptr && c->ai_assistant_instance != nullptr) {
		AIAssistant::Save(index);
	} else {
		AIInstance::SaveEmpty();
	}
}

struct AIASChunkHandler : ChunkHandler {
	AIASChunkHandler() : ChunkHandler('AIAS', CH_TABLE) {}

	void Load() const override
	{
		if (IsSavegameVersionBefore(SLV_AI_ASSISTANT)) return;

		const std::vector<SaveLoad> slt = SlTableHeader(_aia_desc);

		CompanyID index;
		while ((index = (CompanyID)SlIterateArray()) != (CompanyID)-1) {
			if (index >= MAX_COMPANIES) SlErrorCorrupt("Too many AI assistant configs");

			_aia_saveload_name.clear();
			_aia_saveload_version = -1;
			_aia_saveload_settings.clear();
			_aia_saveload_active = false;
			_aia_saveload_categories = AIAC_ALL;
			SlObject(nullptr, slt);

			Company *c = Company::GetIfValid(index);
			if (c == nullptr) {
				AIInstance::LoadEmpty();
				continue;
			}

			if (_game_mode == GM_MENU || (_networking && !_network_server)) {
				AIInstance::LoadEmpty();
				continue;
			}

			c->ai_assistant_allowed_categories = _aia_saveload_categories;

			if (!_aia_saveload_active || _aia_saveload_name.empty()) {
				AIInstance::LoadEmpty();
				continue;
			}

			/* Start the AI assistant with the saved script. */
			AIAssistant::Start(index, _aia_saveload_name, _aia_saveload_version);

			/* Load the saved instance data if we have a running assistant. */
			if (c->ai_assistant_instance != nullptr) {
				c->ai_assistant_config->SetToLoadData(AIInstance::Load(_aia_saveload_version));
			} else {
				AIInstance::LoadEmpty();
			}
		}
	}

	void Save() const override
	{
		SlTableHeader(_aia_desc);

		for (CompanyID i = CompanyID::Begin(); i < MAX_COMPANIES; ++i) {
			SlSetArrayIndex(i);
			SlAutolength(SaveReal_AIAS, i.base());
		}
	}
};

static const AIASChunkHandler AIAS;
static const ChunkHandlerRef ai_assistant_chunk_handlers[] = {
	AIAS,
};

extern const ChunkHandlerTable _ai_assistant_chunk_handlers(ai_assistant_chunk_handlers);
