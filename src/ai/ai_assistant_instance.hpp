/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ai_assistant_instance.hpp The AIAssistantInstance tracks an AI assistant running on a human company. */

#ifndef AI_ASSISTANT_INSTANCE_HPP
#define AI_ASSISTANT_INSTANCE_HPP

#include "ai_instance.hpp"

/** Runtime information about an AI assistant - routes callbacks to ai_assistant_instance instead of ai_instance. */
class AIAssistantInstance : public AIInstance {
public:
	AIAssistantInstance();

	void Initialize(class AIInfo *info);
	int GetSetting(const std::string &name) override;

private:
	void Died() override;
	CommandCallbackData *GetDoCommandCallback() override;
};

#endif /* AI_ASSISTANT_INSTANCE_HPP */
