/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ai_assistant.hpp Base functions for the AI Assistant system. */

#ifndef AI_ASSISTANT_HPP
#define AI_ASSISTANT_HPP

#include "../company_type.h"
#include "../command_type.h"

/**
 * AI Assistant system. Allows a human player to attach an AI script to their company.
 * The AI runs autonomously building routes etc., while the player retains full manual control.
 */
class AIAssistant {
public:
	/**
	 * Start an AI assistant on a human company.
	 * @param company The human company to attach the assistant to.
	 * @param name Name of the AI script to use.
	 * @param version Version of the AI script (-1 for latest).
	 */
	static void Start(CompanyID company, const std::string &name, int version);

	/**
	 * Stop and remove the AI assistant from a company.
	 * @param company The company to remove the assistant from.
	 */
	static void Stop(CompanyID company);

	/**
	 * Pause the AI assistant.
	 * @param company The company whose assistant to pause.
	 */
	static void Pause(CompanyID company);

	/**
	 * Unpause the AI assistant.
	 * @param company The company whose assistant to unpause.
	 */
	static void Unpause(CompanyID company);

	/**
	 * Check if the AI assistant is paused.
	 * @param company The company to check.
	 * @return true if paused.
	 */
	static bool IsPaused(CompanyID company);

	/**
	 * Check if a company has an active AI assistant.
	 * @param company The company to check.
	 * @return true if the company has an active, running assistant.
	 */
	static bool IsActive(CompanyID company);

	/**
	 * Called every game-tick to let AI assistants do something.
	 */
	static void GameLoop();

	/**
	 * Check if a command is allowed by the AI assistant's category filter.
	 * @param company The company to check.
	 * @param cmd The command to check.
	 * @return true if the command is allowed.
	 */
	static bool IsCommandAllowed(CompanyID company, Commands cmd);

	/**
	 * Set the allowed command categories for the AI assistant.
	 * @param company The company to configure.
	 * @param categories Bitmask of AIAssistantCategory values.
	 */
	static void SetAllowedCategories(CompanyID company, uint16_t categories);

	/**
	 * Get the allowed command categories.
	 * @param company The company to query.
	 * @return Bitmask of AIAssistantCategory values.
	 */
	static uint16_t GetAllowedCategories(CompanyID company);

	/**
	 * Stop all running AI assistants.
	 */
	static void StopAll();

	/**
	 * Save AI assistant data for a company.
	 * @param company The company to save.
	 */
	static void Save(CompanyID company);

	/**
	 * Queue an event for the AI assistant.
	 * @param company The company to receive the event.
	 * @param event The event.
	 */
	static void NewEvent(CompanyID company, class ScriptEvent *event);

	/**
	 * Show the AI assistant configuration window.
	 */
	static void ShowWindow();

private:
	static uint frame_counter; ///< Tick counter for the AI assistant code.
};

#endif /* AI_ASSISTANT_HPP */
