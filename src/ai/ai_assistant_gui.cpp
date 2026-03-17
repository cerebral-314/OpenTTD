/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ai_assistant_gui.cpp %Window for configuring and controlling the AI Assistant. */

#include "../stdafx.h"
#include "../company_base.h"
#include "../company_func.h"
#include "../gfx_func.h"
#include "../window_func.h"
#include "../window_gui.h"
#include "../dropdown_type.h"
#include "../dropdown_func.h"
#include "../strings_func.h"
#include "../settings_gui.h"
#include "../sound_func.h"
#include "../textbuf_gui.h"
#include "../core/string_consumer.hpp"
#include "../timer/timer.h"
#include "../timer/timer_window.h"
#include "../industry.h"
#include "../cargotype.h"
#include "../error.h"
#include "../tilehighlight_func.h"
#include "../map_func.h"

#include "ai.hpp"
#include "ai_assistant.hpp"
#include "ai_config.hpp"
#include "ai_info.hpp"
#include "ai_instance.hpp"
#include "../script/script_gui.h"
#include "../script/script_config.hpp"
#include "../script/api/script_log_types.hpp"

#include "table/strings.h"
#include "../widgets/ai_assistant_widget.h"

#include "../safeguards.h"

/** Setting tab categories for filtering AI script settings. */
enum SettingsTab {
	ST_VEHICLES,
	ST_BEHAVIOR,
	ST_INFRASTRUCTURE,
};

/**
 * Check if a setting name belongs to a given tab category.
 * @param name The setting name.
 * @param tab The tab to check against.
 * @return true if the setting belongs to this tab.
 */
static bool SettingBelongsToTab(const std::string &name, SettingsTab tab)
{
	switch (tab) {
		case ST_VEHICLES:
			return name.find("disable_veh_") == 0
				|| name == "usable_cargos"
				|| name.find("_vehicles_per_route") != std::string::npos
				|| name.find("_route_priority") != std::string::npos
				|| name == "ship_aggressiveness"
				|| name.find("train_") == 0
				|| name.find("ship_") == 0;

		case ST_BEHAVIOR:
			return name.find("Avoid") != std::string::npos
				|| name.find("IsAvoid") == 0
				|| name.find("IsPrefer") == 0
				|| name.find("IsForce") == 0
				|| name.find("IsAuto") == 0
				|| name == "disable_prefixed_station_name"
				|| name == "IsDebug";

		case ST_INFRASTRUCTURE:
			return name.find("infra_") == 0
				|| name.find("routing_") == 0;
	}
	return false;
}

/**
 * Map a tab widget ID to its NWID_SELECTION plane index.
 * General=0, Vehicles/Behavior/Infrastructure all map to 1 (shared settings panel), Log=2.
 */
static int GetTabPlane(WidgetID tab)
{
	switch (tab) {
		case WID_AIA_TAB_GENERAL: return 0;
		case WID_AIA_TAB_VEHICLES:
		case WID_AIA_TAB_BEHAVIOR:
		case WID_AIA_TAB_INFRASTRUCTURE: return 1;
		case WID_AIA_TAB_LOG: return 2;
		case WID_AIA_TAB_ROUTES: return 3;
		default: return 0;
	}
}

/** Window for controlling the AI Assistant. */
struct AIAssistantWindow : public Window {
	std::string selected_ai_name{}; ///< Name of the selected AI.
	int selected_ai_version = -1;   ///< Version of the selected AI (-1 = latest).
	Scrollbar *vscroll;              ///< Vertical scrollbar for log panel.
	Scrollbar *hscroll;              ///< Horizontal scrollbar for log panel.
	Scrollbar *settings_vscroll;     ///< Vertical scrollbar for settings panel.
	Scrollbar *routes_vscroll;       ///< Vertical scrollbar for routes panel.
	bool autoscroll = true;          ///< Autoscroll log to bottom.
	int last_vscroll_pos = 0;        ///< Last vertical scroll position (for autoscroll detection).
	static inline WidgetID active_tab = WID_AIA_TAB_GENERAL; ///< Currently active tab.

	int log_line_height = 0;         ///< Height of a row in the log panel.
	int settings_line_height = 0;    ///< Height of a row in the settings panel.
	int routes_line_height = 0;      ///< Height of a row in the routes panel.
	int clicked_button = -1;         ///< The clicked settings button.
	bool clicked_increase = false;   ///< Whether we clicked the increase button.
	bool clicked_dropdown = false;   ///< Whether the dropdown is open.
	bool closing_dropdown = false;   ///< True if the dropdown is currently closing.
	int clicked_row = 0;             ///< The clicked row of settings.

	typedef std::vector<const ScriptConfigItem *> VisibleSettingsList;
	VisibleSettingsList visible_settings{}; ///< Filtered settings for the current tab.

	/* Assist mode state. */
	bool selecting_source = false;           ///< True when user is picking a source area on the map.
	bool selecting_dest = false;             ///< True when user is picking a destination area on the map.
	bool selecting_hub = false;              ///< True when user is picking a hub industry on the map.
	uint16_t source_industry = UINT16_MAX;   ///< Selected source industry index.
	uint16_t dest_industry = UINT16_MAX;     ///< Selected destination industry index.
	uint16_t hub_industry = UINT16_MAX;      ///< Designated hub industry index.
	std::string hub_name{};                  ///< Cached name of hub industry.
	CargoType selected_cargo = INVALID_CARGO; ///< Selected cargo type for assist route.
	uint8_t selected_vehicle_type = UINT8_MAX; ///< Selected vehicle type for assist route (UINT8_MAX = auto).
	std::string source_name{};               ///< Cached name of source industry.
	std::string dest_name{};                 ///< Cached name of destination industry.
	std::vector<CargoType> valid_cargos{};   ///< Cargos valid between source and dest.
	std::vector<std::pair<uint16_t, std::string>> found_industries{}; ///< Industries found in last map selection.

	AIAssistantWindow(WindowDesc &desc, WindowNumber window_number) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_AIA_SCROLLBAR);
		this->hscroll = this->GetScrollbar(WID_AIA_HSCROLLBAR);
		this->hscroll->SetStepSize(10);
		this->settings_vscroll = this->GetScrollbar(WID_AIA_SETTINGS_SCROLLBAR);
		this->routes_vscroll = this->GetScrollbar(WID_AIA_ROUTES_SCROLLBAR);
		this->FinishInitNested(window_number);

		/* If assistant is already active, pre-fill the selected AI. */
		const Company *c = Company::GetIfValid(_local_company);
		if (c != nullptr && c->ai_assistant_info != nullptr) {
			this->selected_ai_name = c->ai_assistant_info->GetName();
			this->selected_ai_version = c->ai_assistant_info->GetVersion();
		}

		this->SetTab(AIAssistantWindow::active_tab);
		this->UpdateModeSelection();
		this->OnInvalidateData();
	}

	/**
	 * Update the mode selection plane to match the current assist mode.
	 */
	void UpdateModeSelection()
	{
		const Company *c = Company::GetIfValid(_local_company);
		int mode = (c != nullptr) ? c->ai_assistant_mode : 0;
		this->GetWidget<NWidgetStacked>(WID_AIA_MODE_SELECTION)->SetDisplayedPlane(mode);
	}

	/**
	 * Get the AI assistant's script config, if available.
	 * @return Pointer to the config, or nullptr.
	 */
	ScriptConfig *GetAssistantConfig() const
	{
		const Company *c = Company::GetIfValid(_local_company);
		if (c == nullptr || c->ai_assistant_config == nullptr) return nullptr;
		return c->ai_assistant_config.get();
	}

	/**
	 * Rebuild the filtered settings list for the currently active settings tab.
	 */
	void RebuildVisibleSettings()
	{
		this->visible_settings.clear();

		SettingsTab tab;
		switch (AIAssistantWindow::active_tab) {
			case WID_AIA_TAB_VEHICLES:       tab = ST_VEHICLES; break;
			case WID_AIA_TAB_BEHAVIOR:       tab = ST_BEHAVIOR; break;
			case WID_AIA_TAB_INFRASTRUCTURE: tab = ST_INFRASTRUCTURE; break;
			default: return;
		}

		ScriptConfig *config = this->GetAssistantConfig();
		if (config == nullptr) return;

		const ScriptConfigItemList *list = config->GetConfigList();
		if (list == nullptr) return;

		for (const auto &item : *list) {
			if (SettingBelongsToTab(item.name, tab)) {
				this->visible_settings.push_back(&item);
			}
		}

		this->settings_vscroll->SetCount(this->visible_settings.size());
	}

	/**
	 * Switch to a given tab.
	 * @param widget The tab widget ID to activate.
	 */
	void SetTab(WidgetID widget)
	{
		this->SetWidgetsLoweredState(false,
			WID_AIA_TAB_GENERAL, WID_AIA_TAB_VEHICLES, WID_AIA_TAB_BEHAVIOR,
			WID_AIA_TAB_INFRASTRUCTURE, WID_AIA_TAB_LOG, WID_AIA_TAB_ROUTES);
		this->LowerWidget(widget);
		AIAssistantWindow::active_tab = widget;

		int plane = GetTabPlane(widget);
		this->GetWidget<NWidgetStacked>(WID_AIA_TAB_SELECTION)->SetDisplayedPlane(plane);

		/* Force layout recalculation so scrollbar capacities are correct for the new tab. */
		this->ReInit();

		/* Rebuild settings when switching to a settings tab. */
		if (plane == 1) {
			this->clicked_button = -1;
			this->clicked_dropdown = false;
			this->closing_dropdown = false;
			this->RebuildVisibleSettings();
		}

		this->SetDirty();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		switch (widget) {
			case WID_AIA_AI_DROPDOWN:
				size.width = std::max(size.width, GetStringBoundingBox(GetString(STR_AI_ASSISTANT_NO_AI)).width + padding.width);
				break;

			case WID_AIA_LOG_PANEL:
				this->log_line_height = GetCharacterHeight(FS_NORMAL) + WidgetDimensions::scaled.vsep_normal;
				fill.height = resize.height = this->log_line_height;
				size.height = 10 * resize.height + WidgetDimensions::scaled.framerect.Vertical();
				break;

			case WID_AIA_SETTINGS_PANEL:
				this->settings_line_height = std::max(SETTING_BUTTON_HEIGHT, (int)GetCharacterHeight(FS_NORMAL)) + padding.height;
				resize.width = 1;
				fill.height = resize.height = this->settings_line_height;
				size.height = 8 * this->settings_line_height;
				break;

			case WID_AIA_ROUTES_PANEL:
				this->routes_line_height = GetCharacterHeight(FS_NORMAL) + padding.height;
				resize.width = 1;
				fill.height = resize.height = this->routes_line_height;
				size.height = 10 * this->routes_line_height;
				break;
		}
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		switch (widget) {
			case WID_AIA_AI_DROPDOWN:
				if (this->selected_ai_name.empty()) {
					return GetString(STR_AI_ASSISTANT_NO_AI);
				}
				return GetString(STR_AI_ASSISTANT_SELECT_AI, this->selected_ai_name);

			case WID_AIA_MODE_DROPDOWN: {
				const Company *c = Company::GetIfValid(_local_company);
				int mode = (c != nullptr) ? c->ai_assistant_mode : 0;
				std::string mode_name = GetString(mode == 1 ? STR_AI_ASSISTANT_MODE_ASSIST : STR_AI_ASSISTANT_MODE_AUTO);
				return GetString(STR_AI_ASSISTANT_MODE_DROPDOWN, mode_name);
			}

			case WID_AIA_CARGO_DROPDOWN:
				if (this->selected_cargo == INVALID_CARGO) {
					return GetString(STR_AI_ASSISTANT_CARGO_NONE);
				}
				return GetString(STR_AI_ASSISTANT_CARGO_SELECT, GetString(CargoSpec::Get(this->selected_cargo)->name));

			case WID_AIA_VEHICLE_DROPDOWN: {
				if (this->selected_vehicle_type == UINT8_MAX) {
					return GetString(STR_AI_ASSISTANT_VEHICLE_AUTO);
				}
				static const char *vt_names[] = {"Train", "Road Vehicle", "Ship", "Aircraft"};
				int idx = this->selected_vehicle_type;
				std::string name = (idx >= 0 && idx < 4) ? vt_names[idx] : "???";
				return GetString(STR_AI_ASSISTANT_VEHICLE_SELECT, name);
			}

			default:
				return this->Window::GetWidgetString(widget, stringid);
		}
	}

	/**
	 * Get the log data for the AI assistant, if available.
	 * @return Pointer to log data, or nullptr if no assistant is running.
	 */
	ScriptLogTypes::LogData *GetLogData() const
	{
		const Company *c = Company::GetIfValid(_local_company);
		if (c == nullptr || c->ai_assistant_instance == nullptr) return nullptr;
		return &c->ai_assistant_instance->GetLogData();
	}

	void UpdateLogScroll()
	{
		ScriptLogTypes::LogData *log = this->GetLogData();
		if (log == nullptr) {
			this->vscroll->SetCount(0);
			this->hscroll->SetCount(0);
			return;
		}

		int scroll_count = static_cast<int>(log->size());
		if (this->vscroll->GetCount() != scroll_count) {
			this->vscroll->SetCount(scroll_count);
			this->SetWidgetDirty(WID_AIA_SCROLLBAR);
		}

		if (log->empty()) return;

		/* Detect when the user scrolls. Enable autoscroll when the bottom-most line becomes visible. */
		if (this->last_vscroll_pos != this->vscroll->GetPosition()) {
			this->autoscroll = this->vscroll->GetPosition() + this->vscroll->GetCapacity() >= static_cast<int>(log->size());
		}

		if (this->autoscroll && this->vscroll->SetPosition(static_cast<int>(log->size()))) {
			this->SetWidgetDirty(WID_AIA_SCROLLBAR);
			this->SetWidgetDirty(WID_AIA_LOG_PANEL);
		}

		this->last_vscroll_pos = this->vscroll->GetPosition();

		/* Update horizontal scrollbar with max line width. */
		uint max_width = 0;
		for (auto &line : *log) {
			if (line.width == 0) line.width = GetStringBoundingBox(line.text).width;
			max_width = std::max(max_width, line.width);
		}
		this->hscroll->SetCount(max_width + WidgetDimensions::scaled.framerect.Horizontal());
	}

	void OnPaint() override
	{
		if (AIAssistantWindow::active_tab == WID_AIA_TAB_LOG) {
			this->UpdateLogScroll();
		}
		if (this->closing_dropdown) {
			this->closing_dropdown = false;
			this->clicked_dropdown = false;
		}
		this->DrawWidgets();
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;

		const Company *c = Company::GetIfValid(_local_company);
		bool is_active = AIAssistant::IsActive(_local_company);
		bool is_paused = is_active && AIAssistant::IsPaused(_local_company);
		bool has_selection = !this->selected_ai_name.empty();

		/* AI dropdown - disable when running. */
		this->SetWidgetDisabledState(WID_AIA_AI_DROPDOWN, is_active);

		/* Start/Stop button text and state. */
		if (is_active) {
			this->GetWidget<NWidgetCore>(WID_AIA_START_STOP)->SetStringTip(STR_AI_ASSISTANT_STOP, STR_AI_ASSISTANT_STOP_TOOLTIP);
		} else {
			this->GetWidget<NWidgetCore>(WID_AIA_START_STOP)->SetStringTip(STR_AI_ASSISTANT_START, STR_AI_ASSISTANT_START_TOOLTIP);
		}
		this->SetWidgetDisabledState(WID_AIA_START_STOP, !is_active && !has_selection);

		/* Pause/Resume button. */
		if (is_paused) {
			this->GetWidget<NWidgetCore>(WID_AIA_PAUSE_RESUME)->SetStringTip(STR_AI_ASSISTANT_RESUME, STR_AI_ASSISTANT_RESUME_TOOLTIP);
		} else {
			this->GetWidget<NWidgetCore>(WID_AIA_PAUSE_RESUME)->SetStringTip(STR_AI_ASSISTANT_PAUSE, STR_AI_ASSISTANT_PAUSE_TOOLTIP);
		}
		this->SetWidgetDisabledState(WID_AIA_PAUSE_RESUME, !is_active);

		/* Category checkboxes. */
		uint16_t cats = (c != nullptr) ? c->ai_assistant_allowed_categories : AIAC_ALL;
		this->SetWidgetLoweredState(WID_AIA_CAT_LANDSCAPE,    (cats & AIAC_LANDSCAPE) != 0);
		this->SetWidgetLoweredState(WID_AIA_CAT_VEHICLE_BUY,  (cats & AIAC_VEHICLE_BUY) != 0);
		this->SetWidgetLoweredState(WID_AIA_CAT_MONEY,         (cats & AIAC_MONEY) != 0);
		this->SetWidgetLoweredState(WID_AIA_CAT_VEHICLE_MGMT, (cats & AIAC_VEHICLE_MGMT) != 0);
		this->SetWidgetLoweredState(WID_AIA_CAT_ROUTES,        (cats & AIAC_ROUTES) != 0);
		this->SetWidgetLoweredState(WID_AIA_CAT_OTHER,         (cats & AIAC_OTHER) != 0);

		/* Rebuild settings if on a settings tab. */
		if (GetTabPlane(AIAssistantWindow::active_tab) == 1) {
			this->RebuildVisibleSettings();
		}
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		switch (widget) {
			case WID_AIA_STATUS: {
				const Company *c = Company::GetIfValid(_local_company);
				bool is_active = AIAssistant::IsActive(_local_company);

				if (!is_active) {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_STATUS_STOPPED), TC_FROMSTRING, SA_LEFT);
				} else if (AIAssistant::IsPaused(_local_company)) {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_STATUS_PAUSED, c->ai_assistant_info->GetName(), c->ai_assistant_info->GetVersion()), TC_FROMSTRING, SA_LEFT);
				} else {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_STATUS_RUNNING, c->ai_assistant_info->GetName(), c->ai_assistant_info->GetVersion()), TC_FROMSTRING, SA_LEFT);
				}
				break;
			}

			case WID_AIA_LOG_PANEL:
				this->DrawLogPanel(r);
				break;

			case WID_AIA_SETTINGS_PANEL:
				this->DrawSettingsPanel(r);
				break;

			case WID_AIA_SOURCE_LABEL:
				if (this->source_industry != UINT16_MAX) {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_SOURCE_SET, this->source_name), TC_FROMSTRING, SA_LEFT);
				} else {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_SOURCE_NONE), TC_FROMSTRING, SA_LEFT);
				}
				break;

			case WID_AIA_DEST_LABEL:
				if (this->dest_industry != UINT16_MAX) {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_DEST_SET, this->dest_name), TC_FROMSTRING, SA_LEFT);
				} else {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_DEST_NONE), TC_FROMSTRING, SA_LEFT);
				}
				break;

			case WID_AIA_HUB_LABEL:
				if (this->hub_industry != UINT16_MAX) {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_HUB_SET, this->hub_name), TC_FROMSTRING, SA_LEFT);
				} else {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_HUB_NONE), TC_FROMSTRING, SA_LEFT);
				}
				break;

			case WID_AIA_ASSIST_STATUS: {
				const Company *c = Company::GetIfValid(_local_company);
				if (c != nullptr && c->ai_assistant_request.pending) {
					DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_ASSIST_BUILDING), TC_FROMSTRING, SA_LEFT);
				} else {
					std::string *est = this->GetAssistEstimateText();
					if (est != nullptr && !est->empty()) {
						DrawString(r.left, r.right, r.top, *est, TC_LIGHT_BLUE, SA_LEFT | SA_FORCE);
					} else {
						DrawString(r.left, r.right, r.top, GetString(STR_AI_ASSISTANT_ASSIST_IDLE), TC_FROMSTRING, SA_LEFT);
					}
				}
				break;
			}

			case WID_AIA_ROUTES_PANEL:
				this->DrawRoutesPanel(r);
				break;
		}
	}

	ScriptLogTypes::RouteDisplayData *GetRouteDisplayData() const
	{
		const Company *c = Company::GetIfValid(_local_company);
		if (c == nullptr || c->ai_assistant_instance == nullptr) return nullptr;
		return &c->ai_assistant_instance->GetRouteDisplayData();
	}

	void DrawRoutesPanel(const Rect &r) const
	{
		ScriptLogTypes::RouteDisplayData *data = this->GetRouteDisplayData();
		if (data == nullptr || data->empty()) {
			DrawString(r.left, r.right, r.top + WidgetDimensions::scaled.frametext.top,
				GetString(STR_AI_ASSISTANT_NO_ROUTES), TC_FROMSTRING, SA_HOR_CENTER);
			return;
		}

		/* Each route takes 2 visual lines. */
		int total_lines = static_cast<int>(data->size()) * 2;
		this->routes_vscroll->SetCount(total_lines);

		Rect fr = r.Shrink(WidgetDimensions::scaled.frametext, RectPadding::zero);
		int y = fr.top;
		int line_h = this->routes_line_height;

		int first_visible = this->routes_vscroll->GetPosition();
		int visible_count = this->routes_vscroll->GetCapacity();

		for (int i = first_visible; i < first_visible + visible_count && i < total_lines; i++) {
			int route_idx = i / 2;
			bool is_detail_line = (i % 2 == 1);
			const auto &entry = (*data)[route_idx];

			if (!is_detail_line) {
				DrawString(fr.left, fr.right, y, entry.line1, TC_WHITE, SA_LEFT | SA_FORCE);
			} else {
				DrawString(fr.left + 12, fr.right, y, entry.line2, TC_LIGHT_BLUE, SA_LEFT | SA_FORCE);
			}
			y += line_h;
		}
	}

	void DrawLogPanel(const Rect &r) const
	{
		const ScriptLogTypes::LogData *log = this->GetLogData();
		if (log == nullptr || log->empty()) return;

		Rect fr = r.Shrink(WidgetDimensions::scaled.framerect);

		/* Setup a clipping rectangle. */
		DrawPixelInfo tmp_dpi;
		if (!FillDrawPixelInfo(&tmp_dpi, fr)) return;
		/* Keep coordinates relative to the window. */
		tmp_dpi.left += fr.left;
		tmp_dpi.top += fr.top;

		AutoRestoreBackup dpi_backup(_cur_dpi, &tmp_dpi);

		fr = ScrollRect(fr, *this->hscroll, 1);

		auto [first, last] = this->vscroll->GetVisibleRangeIterators(*log);
		for (auto it = first; it != last; ++it) {
			const ScriptLogTypes::LogLine &line = *it;

			TextColour colour;
			switch (line.type) {
				case ScriptLogTypes::LOG_SQ_INFO:  colour = TC_BLACK;  break;
				case ScriptLogTypes::LOG_SQ_ERROR: colour = TC_WHITE;  break;
				case ScriptLogTypes::LOG_INFO:     colour = TC_BLACK;  break;
				case ScriptLogTypes::LOG_WARNING:  colour = TC_YELLOW; break;
				case ScriptLogTypes::LOG_ERROR:    colour = TC_RED;    break;
				default:                           colour = TC_BLACK;  break;
			}

			DrawString(fr, line.text, colour, SA_LEFT | SA_FORCE);
			fr.top += this->log_line_height;
		}
	}

	/**
	 * Draw the settings panel for Vehicles/Behavior/Infrastructure tabs.
	 */
	void DrawSettingsPanel(const Rect &r) const
	{
		if (this->visible_settings.empty()) {
			DrawString(r.left, r.right, r.top + WidgetDimensions::scaled.frametext.top,
				GetString(STR_AI_ASSISTANT_NO_SETTINGS), TC_FROMSTRING, SA_HOR_CENTER);
			return;
		}

		ScriptConfig *config = this->GetAssistantConfig();
		if (config == nullptr) return;

		Rect ir = r.Shrink(WidgetDimensions::scaled.frametext, RectPadding::zero);
		bool rtl = _current_text_dir == TD_RTL;
		Rect br = ir.WithWidth(SETTING_BUTTON_WIDTH, rtl);
		Rect tr = ir.Indent(SETTING_BUTTON_WIDTH + WidgetDimensions::scaled.hsep_wide, rtl);

		int y = r.top;
		int button_y_offset = (this->settings_line_height - SETTING_BUTTON_HEIGHT) / 2;
		int text_y_offset = (this->settings_line_height - (int)GetCharacterHeight(FS_NORMAL)) / 2;

		const auto [first, last] = this->settings_vscroll->GetVisibleRangeIterators(this->visible_settings);
		for (auto it = first; it != last; ++it) {
			const ScriptConfigItem &config_item = **it;
			int current_value = config->GetSetting(config_item.name);
			bool editable = config_item.flags.Test(ScriptConfigFlag::InGame);

			if (config_item.flags.Test(ScriptConfigFlag::Boolean)) {
				DrawBoolButton(br.left, y + button_y_offset, COLOUR_YELLOW, COLOUR_MAUVE, current_value != 0, editable);
			} else {
				int i = static_cast<int>(std::distance(std::begin(this->visible_settings), it));
				if (config_item.complete_labels) {
					DrawDropDownButton(br.left, y + button_y_offset, COLOUR_YELLOW, this->clicked_row == i && this->clicked_dropdown, editable);
				} else {
					DrawArrowButtons(br.left, y + button_y_offset, COLOUR_YELLOW, (this->clicked_button == i) ? 1 + (this->clicked_increase != rtl) : 0, editable && current_value > config_item.min_value, editable && current_value < config_item.max_value);
				}
			}

			DrawString(tr.left, tr.right, y + text_y_offset, config_item.GetString(current_value), config_item.GetColour());
			y += this->settings_line_height;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			/* Tab buttons. */
			case WID_AIA_TAB_GENERAL:
			case WID_AIA_TAB_VEHICLES:
			case WID_AIA_TAB_BEHAVIOR:
			case WID_AIA_TAB_INFRASTRUCTURE:
			case WID_AIA_TAB_LOG:
			case WID_AIA_TAB_ROUTES:
				SndClickBeep();
				this->SetTab(widget);
				break;

			case WID_AIA_AI_DROPDOWN: {
				/* Build dropdown list from available AIs. */
				DropDownList list;
				int selected = -1;
				int idx = 0;
				const ScriptInfoList *info_list = AI::GetUniqueInfoList();
				if (info_list != nullptr) {
					for (const auto &item : *info_list) {
						ScriptInfo *info = item.second;
						list.push_back(MakeDropDownListStringItem(GetString(STR_AI_CONFIG_NAME_VERSION, info->GetName(), info->GetVersion()), idx));
						if (info->GetName() == this->selected_ai_name) selected = idx;
						idx++;
					}
				}
				if (!list.empty()) {
					ShowDropDownList(this, std::move(list), selected, WID_AIA_AI_DROPDOWN);
				}
				break;
			}

			case WID_AIA_START_STOP: {
				if (AIAssistant::IsActive(_local_company)) {
					AIAssistant::Stop(_local_company);
				} else if (!this->selected_ai_name.empty()) {
					AIAssistant::Start(_local_company, this->selected_ai_name, this->selected_ai_version);
				}
				this->InvalidateData();
				break;
			}

			case WID_AIA_PAUSE_RESUME: {
				if (!AIAssistant::IsActive(_local_company)) break;
				if (AIAssistant::IsPaused(_local_company)) {
					AIAssistant::Unpause(_local_company);
				} else {
					AIAssistant::Pause(_local_company);
				}
				this->InvalidateData();
				break;
			}

			case WID_AIA_CAT_LANDSCAPE:
			case WID_AIA_CAT_VEHICLE_BUY:
			case WID_AIA_CAT_MONEY:
			case WID_AIA_CAT_VEHICLE_MGMT:
			case WID_AIA_CAT_ROUTES:
			case WID_AIA_CAT_OTHER: {
				uint16_t bit = 1 << (widget - WID_AIA_CAT_LANDSCAPE);
				uint16_t cats = AIAssistant::GetAllowedCategories(_local_company);
				cats ^= bit; /* Toggle the bit. */
				AIAssistant::SetAllowedCategories(_local_company, cats);
				this->InvalidateData();
				break;
			}

			case WID_AIA_SETTINGS_PANEL: {
				this->HandleSettingsClick(pt, widget);
				break;
			}

			case WID_AIA_MODE_DROPDOWN: {
				DropDownList list;
				list.push_back(MakeDropDownListStringItem(GetString(STR_AI_ASSISTANT_MODE_AUTO), 0));
				list.push_back(MakeDropDownListStringItem(GetString(STR_AI_ASSISTANT_MODE_ASSIST), 1));
				Company *c = Company::GetIfValid(_local_company);
				int current = (c != nullptr) ? c->ai_assistant_mode : 0;
				ShowDropDownList(this, std::move(list), current, WID_AIA_MODE_DROPDOWN);
				break;
			}

			case WID_AIA_SELECT_SOURCE: {
				this->selecting_source = true;
				this->selecting_dest = false;
				SetObjectToPlaceWnd(SPR_CURSOR_QUERY, PAL_NONE, HT_RECT, this);
				break;
			}

			case WID_AIA_SELECT_DEST: {
				this->selecting_source = false;
				this->selecting_dest = true;
				SetObjectToPlaceWnd(SPR_CURSOR_QUERY, PAL_NONE, HT_RECT, this);
				break;
			}

			case WID_AIA_CARGO_DROPDOWN: {
				if (this->valid_cargos.empty()) break;
				DropDownList list;
				for (CargoType ct : this->valid_cargos) {
					const CargoSpec *cs = CargoSpec::Get(ct);
					list.push_back(MakeDropDownListStringItem(GetString(cs->name), ct));
				}
				ShowDropDownList(this, std::move(list), this->selected_cargo, WID_AIA_CARGO_DROPDOWN);
				break;
			}

			case WID_AIA_VEHICLE_DROPDOWN: {
				DropDownList list;
				list.push_back(MakeDropDownListStringItem("Auto (best)", UINT8_MAX));
				list.push_back(MakeDropDownListStringItem("Train", 0));
				list.push_back(MakeDropDownListStringItem("Road Vehicle", 1));
				list.push_back(MakeDropDownListStringItem("Ship", 2));
				list.push_back(MakeDropDownListStringItem("Aircraft", 3));
				ShowDropDownList(this, std::move(list), this->selected_vehicle_type, WID_AIA_VEHICLE_DROPDOWN);
				break;
			}

			case WID_AIA_DESIGNATE_HUB: {
				this->selecting_source = false;
				this->selecting_dest = false;
				this->selecting_hub = true;
				SetObjectToPlaceWnd(SPR_CURSOR_QUERY, PAL_NONE, HT_RECT, this);
				break;
			}

			case WID_AIA_BUILD_ROUTE: {
				if (this->source_industry == UINT16_MAX || this->dest_industry == UINT16_MAX || this->selected_cargo == INVALID_CARGO) break;
				Company *c = Company::GetIfValid(_local_company);
				if (c == nullptr || !c->ai_assistant_active) break;
				c->ai_assistant_request.source_industry = this->source_industry;
				c->ai_assistant_request.dest_industry = this->dest_industry;
				c->ai_assistant_request.cargo = this->selected_cargo;
				c->ai_assistant_request.vehicle_type = this->selected_vehicle_type;
				c->ai_assistant_request.pending = true;
				this->SetDirty();
				break;
			}
		}
	}

	/**
	 * Handle a click on the settings panel.
	 */
	void HandleSettingsClick(Point pt, WidgetID widget)
	{
		ScriptConfig *config = this->GetAssistantConfig();
		if (config == nullptr) return;

		auto it = this->settings_vscroll->GetScrolledItemFromWidget(this->visible_settings, pt.y, this, widget);
		if (it == this->visible_settings.end()) return;

		const ScriptConfigItem &config_item = **it;
		if (!config_item.flags.Test(ScriptConfigFlag::InGame)) return;

		int num = static_cast<int>(it - this->visible_settings.begin());
		if (this->clicked_row != num) {
			this->CloseChildWindows(WC_QUERY_STRING);
			this->CloseChildWindows(WC_DROPDOWN_MENU);
			this->clicked_row = num;
			this->clicked_dropdown = false;
		}

		bool bool_item = config_item.flags.Test(ScriptConfigFlag::Boolean);

		Rect r = this->GetWidget<NWidgetBase>(widget)->GetCurrentRect().Shrink(WidgetDimensions::scaled.frametext, RectPadding::zero);
		int x = pt.x - r.left;
		if (_current_text_dir == TD_RTL) x = r.Width() - 1 - x;

		int old_val = config->GetSetting(config_item.name);
		if (!bool_item && IsInsideMM(x, 0, SETTING_BUTTON_WIDTH) && config_item.complete_labels) {
			if (this->clicked_dropdown) {
				this->CloseChildWindows(WC_DROPDOWN_MENU);
				this->clicked_dropdown = false;
				this->closing_dropdown = false;
			} else {
				int rel_y = (pt.y - r.top) % this->settings_line_height;

				Rect wi_rect;
				wi_rect.left = pt.x - (_current_text_dir == TD_RTL ? SETTING_BUTTON_WIDTH - 1 - x : x);
				wi_rect.right = wi_rect.left + SETTING_BUTTON_WIDTH - 1;
				wi_rect.top = pt.y - rel_y + (this->settings_line_height - SETTING_BUTTON_HEIGHT) / 2;
				wi_rect.bottom = wi_rect.top + SETTING_BUTTON_HEIGHT - 1;

				if (pt.y >= wi_rect.top && pt.y <= wi_rect.bottom) {
					this->clicked_dropdown = true;
					this->closing_dropdown = false;

					DropDownList list;
					for (int i = config_item.min_value; i <= config_item.max_value; i++) {
						list.push_back(MakeDropDownListStringItem(GetString(STR_JUST_RAW_STRING, config_item.labels.find(i)->second), i));
					}

					ShowDropDownListAt(this, std::move(list), old_val, WID_AIA_SETTING_DROPDOWN, wi_rect, COLOUR_ORANGE);
				}
			}
		} else if (IsInsideMM(x, 0, SETTING_BUTTON_WIDTH)) {
			int new_val = old_val;
			if (bool_item) {
				new_val = !new_val;
			} else if (x >= SETTING_BUTTON_WIDTH / 2) {
				new_val += config_item.step_size;
				if (new_val > config_item.max_value) new_val = config_item.max_value;
				this->clicked_increase = true;
			} else {
				new_val -= config_item.step_size;
				if (new_val < config_item.min_value) new_val = config_item.min_value;
				this->clicked_increase = false;
			}

			if (new_val != old_val) {
				config->SetSetting(config_item.name, new_val);
				this->clicked_button = num;
				this->unclick_timeout.Reset();
			}
		} else if (!bool_item && !config_item.complete_labels) {
			ShowQueryString(GetString(STR_JUST_INT, old_val), STR_CONFIG_SETTING_QUERY_CAPTION, 10 + 1 + 1, this, CS_NUMERAL_SIGNED, {});
		}
		this->SetDirty();
	}

	void OnQueryTextFinished(std::optional<std::string> str) override
	{
		if (!str.has_value()) return;
		auto value = ParseInteger<int32_t>(*str, 10, true);
		if (!value.has_value()) return;
		this->SetSettingValue(*value);
	}

	void OnDropdownSelect(WidgetID widget, int index, [[maybe_unused]] int click_result) override
	{
		if (widget == WID_AIA_AI_DROPDOWN) {
			const ScriptInfoList *info_list = AI::GetUniqueInfoList();
			if (info_list == nullptr) return;

			int idx = 0;
			for (const auto &item : *info_list) {
				if (idx == index) {
					ScriptInfo *info = item.second;
					this->selected_ai_name = info->GetName();
					this->selected_ai_version = info->GetVersion();
					break;
				}
				idx++;
			}
			this->InvalidateData();
		} else if (widget == WID_AIA_SETTING_DROPDOWN) {
			assert(this->clicked_dropdown);
			this->SetSettingValue(index);
		} else if (widget == WID_AIA_MODE_DROPDOWN) {
			Company *c = Company::GetIfValid(_local_company);
			if (c != nullptr) {
				c->ai_assistant_mode = static_cast<uint8_t>(index);
				this->UpdateModeSelection();
				this->InvalidateData();
			}
		} else if (widget == WID_AIA_CARGO_DROPDOWN) {
			this->selected_cargo = static_cast<CargoType>(index);
			this->UpdateAssistRequestFields();
			this->SetDirty();
		} else if (widget == WID_AIA_VEHICLE_DROPDOWN) {
			this->selected_vehicle_type = static_cast<uint8_t>(index);
			this->UpdateAssistRequestFields();
			this->SetDirty();
		} else if (widget == WID_AIA_SELECT_SOURCE) {
			/* Industry selected from map scan dropdown. */
			this->source_industry = static_cast<uint16_t>(index);
			const Industry *ind = Industry::GetIfValid(this->source_industry);
			this->source_name = (ind != nullptr) ? ind->GetCachedName() : "???";
			this->selecting_source = false;
			this->UpdateValidCargos();
			this->UpdateAssistRequestFields();
			this->SetDirty();
		} else if (widget == WID_AIA_SELECT_DEST) {
			/* Industry selected from map scan dropdown. */
			this->dest_industry = static_cast<uint16_t>(index);
			const Industry *ind = Industry::GetIfValid(this->dest_industry);
			this->dest_name = (ind != nullptr) ? ind->GetCachedName() : "???";
			this->selecting_dest = false;
			this->UpdateValidCargos();
			this->UpdateAssistRequestFields();
			this->SetDirty();
		} else if (widget == WID_AIA_DESIGNATE_HUB) {
			/* Hub industry selected from map scan dropdown. */
			uint16_t selected = static_cast<uint16_t>(index);
			const Industry *ind = Industry::GetIfValid(selected);
			if (ind == nullptr) return;

			/* Validate: must accept at least 3 cargos (processing/multi-input industry). */
			int accept_count = 0;
			for (const auto &a : ind->accepted) {
				if (IsValidCargoType(a.cargo)) accept_count++;
			}
			if (accept_count < 3) {
				ShowErrorMessage(GetEncodedString(STR_AI_ASSISTANT_HUB_TOO_FEW_INPUTS), {}, WL_INFO);
				return;
			}

			this->hub_industry = selected;
			this->hub_name = ind->GetCachedName();
			this->selecting_hub = false;

			/* Send hub designation to the AI. */
			Company *c = Company::GetIfValid(_local_company);
			if (c != nullptr && c->ai_assistant_active) {
				c->ai_assistant_hub_industry = this->hub_industry;
				c->ai_assistant_hub_pending = true;
			}
			this->SetDirty();
		}
	}

	void OnDropdownClose(Point, WidgetID widget, int, int, bool) override
	{
		if (widget != WID_AIA_SETTING_DROPDOWN) return;
		assert(this->clicked_dropdown);
		this->closing_dropdown = true;
		this->SetDirty();
	}

	void OnResize() override
	{
		this->vscroll->SetCapacityFromWidget(this, WID_AIA_LOG_PANEL, WidgetDimensions::scaled.framerect.Vertical());
		this->hscroll->SetCapacityFromWidget(this, WID_AIA_LOG_PANEL, WidgetDimensions::scaled.framerect.Horizontal());
		this->settings_vscroll->SetCapacityFromWidget(this, WID_AIA_SETTINGS_PANEL);
		this->routes_vscroll->SetCapacityFromWidget(this, WID_AIA_ROUTES_PANEL);
	}

	void OnGameTick() override
	{
		/* Periodically refresh to update status display and log. */
		this->SetDirty();
	}

	/** When reset, unclick the button after a small timeout. */
	TimeoutTimer<TimerWindow> unclick_timeout = {std::chrono::milliseconds(150), [this]() {
		this->clicked_button = -1;
		this->SetDirty();
	}};

	void OnPlaceObject([[maybe_unused]] Point pt, TileIndex tile) override
	{
		VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_DEMOLISH_AREA);
	}

	void OnPlaceDrag(ViewportPlaceMethod select_method, [[maybe_unused]] ViewportDragDropSelectionProcess select_proc, [[maybe_unused]] Point pt) override
	{
		VpSelectTilesWithMethod(pt.x, pt.y, select_method);
	}

	void OnPlaceMouseUp([[maybe_unused]] ViewportPlaceMethod select_method, [[maybe_unused]] ViewportDragDropSelectionProcess select_proc, [[maybe_unused]] Point pt, TileIndex start_tile, TileIndex end_tile) override
	{
		if (start_tile == INVALID_TILE || end_tile == INVALID_TILE) return;

		/* Compute rectangle bounds. */
		uint x1 = TileX(start_tile), y1 = TileY(start_tile);
		uint x2 = TileX(end_tile), y2 = TileY(end_tile);
		if (x1 > x2) std::swap(x1, x2);
		if (y1 > y2) std::swap(y1, y2);

		/* Scan industries whose footprint overlaps the selected rectangle. */
		this->found_industries.clear();
		DropDownList list;
		OrthogonalTileArea selection(TileXY(x1, y1), TileXY(x2, y2));
		for (const Industry *ind : Industry::Iterate()) {
			if (ind->location.Intersects(selection)) {
				std::string name = ind->GetCachedName();
				int idx = static_cast<int>(ind->index.base());
				this->found_industries.push_back(std::make_pair(static_cast<uint16_t>(idx), name));
				list.push_back(MakeDropDownListStringItem(std::move(name), idx));
			}
		}

		/* Save anchor BEFORE ResetObjectToPlace(), which triggers OnPlaceObjectAbort()
		 * and clears selecting_source / selecting_dest / selecting_hub. */
		WidgetID anchor = this->selecting_hub ? WID_AIA_DESIGNATE_HUB
			: (this->selecting_source ? WID_AIA_SELECT_SOURCE : WID_AIA_SELECT_DEST);

		ResetObjectToPlace();

		if (list.empty()) {
			ShowErrorMessage(GetEncodedString(STR_AI_ASSISTANT_NO_INDUSTRIES), {}, WL_INFO);
			return;
		}

		/* If only one industry found, auto-select it without showing a dropdown. */
		if (list.size() == 1) {
			int idx = static_cast<int>(this->found_industries[0].first);
			this->OnDropdownSelect(anchor, idx, 0);
			return;
		}

		ShowDropDownList(this, std::move(list), -1, anchor);
	}

	void OnPlaceObjectAbort() override
	{
		this->selecting_source = false;
		this->selecting_dest = false;
		this->selecting_hub = false;
	}

	/**
	 * Compute valid cargos that the source produces and the destination accepts.
	 */
	void UpdateValidCargos()
	{
		this->valid_cargos.clear();
		this->selected_cargo = INVALID_CARGO;

		if (this->source_industry == UINT16_MAX || this->dest_industry == UINT16_MAX) return;

		const Industry *src = Industry::GetIfValid(this->source_industry);
		const Industry *dst = Industry::GetIfValid(this->dest_industry);
		if (src == nullptr || dst == nullptr) return;

		/* Find cargos the source produces. */
		std::vector<CargoType> src_cargos;
		for (const auto &p : src->produced) {
			if (IsValidCargoType(p.cargo)) src_cargos.push_back(p.cargo);
		}

		/* Keep only cargos the destination accepts. */
		for (const auto &a : dst->accepted) {
			if (!IsValidCargoType(a.cargo)) continue;
			for (CargoType sc : src_cargos) {
				if (sc == a.cargo) {
					this->valid_cargos.push_back(sc);
					break;
				}
			}
		}

		/* Auto-select if only one valid cargo. */
		if (this->valid_cargos.size() == 1) {
			this->selected_cargo = this->valid_cargos[0];
		}
	}

	/**
	 * Push current assist selections to the company request fields so the AI can compute estimates.
	 */
	void UpdateAssistRequestFields()
	{
		Company *c = Company::GetIfValid(_local_company);
		if (c == nullptr) return;
		c->ai_assistant_request.source_industry = this->source_industry;
		c->ai_assistant_request.dest_industry = this->dest_industry;
		c->ai_assistant_request.cargo = this->selected_cargo;
		c->ai_assistant_request.vehicle_type = this->selected_vehicle_type;
	}

	std::string *GetAssistEstimateText() const
	{
		const Company *c = Company::GetIfValid(_local_company);
		if (c == nullptr || c->ai_assistant_instance == nullptr) return nullptr;
		return &c->ai_assistant_instance->GetAssistEstimateText();
	}

private:
	void SetSettingValue(int value)
	{
		ScriptConfig *config = this->GetAssistantConfig();
		if (config == nullptr) return;
		if (this->clicked_row < 0 || this->clicked_row >= static_cast<int>(this->visible_settings.size())) return;

		const ScriptConfigItem &config_item = *this->visible_settings[this->clicked_row];
		if (!config_item.flags.Test(ScriptConfigFlag::InGame)) return;
		config->SetSetting(config_item.name, value);
		this->SetDirty();
	}
};

/** Widget definition for the AI Assistant window. */
static constexpr std::initializer_list<NWidgetPart> _nested_ai_assistant_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, COLOUR_GREY),
		NWidget(WWT_CAPTION, COLOUR_GREY), SetStringTip(STR_AI_ASSISTANT_CAPTION, STR_TOOLTIP_WINDOW_TITLE_DRAG_THIS),
		NWidget(WWT_SHADEBOX, COLOUR_GREY),
		NWidget(WWT_DEFSIZEBOX, COLOUR_GREY),
		NWidget(WWT_STICKYBOX, COLOUR_GREY),
	EndContainer(),

	/* Tab buttons row */
	NWidget(WWT_PANEL, COLOUR_GREY),
		NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPadding(WidgetDimensions::unscaled.sparse),
			NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_TAB_GENERAL),        SetMinimalTextLines(2, 0), SetStringTip(STR_AI_ASSISTANT_TAB_GENERAL, STR_AI_ASSISTANT_TAB_GENERAL_TOOLTIP),         SetFill(1, 0), SetResize(1, 0),
			NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_TAB_VEHICLES),       SetMinimalTextLines(2, 0), SetStringTip(STR_AI_ASSISTANT_TAB_VEHICLES, STR_AI_ASSISTANT_TAB_VEHICLES_TOOLTIP),       SetFill(1, 0), SetResize(1, 0),
			NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_TAB_BEHAVIOR),       SetMinimalTextLines(2, 0), SetStringTip(STR_AI_ASSISTANT_TAB_BEHAVIOR, STR_AI_ASSISTANT_TAB_BEHAVIOR_TOOLTIP),       SetFill(1, 0), SetResize(1, 0),
			NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_TAB_INFRASTRUCTURE), SetMinimalTextLines(2, 0), SetStringTip(STR_AI_ASSISTANT_TAB_INFRA, STR_AI_ASSISTANT_TAB_INFRA_TOOLTIP),             SetFill(1, 0), SetResize(1, 0),
			NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_TAB_LOG),            SetMinimalTextLines(2, 0), SetStringTip(STR_AI_ASSISTANT_TAB_LOG, STR_AI_ASSISTANT_TAB_LOG_TOOLTIP),                 SetFill(1, 0), SetResize(1, 0),
			NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_TAB_ROUTES),         SetMinimalTextLines(2, 0), SetStringTip(STR_AI_ASSISTANT_TAB_ROUTES, STR_AI_ASSISTANT_TAB_ROUTES_TOOLTIP),           SetFill(1, 0), SetResize(1, 0),
		EndContainer(),
	EndContainer(),

	/* Tab content area - 3 planes: General(0), Settings(1), Log(2) */
	NWidget(NWID_SELECTION, INVALID_COLOUR, WID_AIA_TAB_SELECTION),
		/* Plane 0: General - AI selection, controls, mode, categories/assist, status */
		NWidget(WWT_PANEL, COLOUR_GREY, WID_AIA_BACKGROUND), SetResize(1, 1),
			NWidget(NWID_VERTICAL), SetPadding(WidgetDimensions::unscaled.sparse),
				NWidget(NWID_VERTICAL), SetPIP(0, WidgetDimensions::unscaled.vsep_wide, 0),
					/* AI Selection */
					NWidget(WWT_DROPDOWN, COLOUR_YELLOW, WID_AIA_AI_DROPDOWN), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_SELECT_AI, STR_AI_ASSISTANT_SELECT_AI_TOOLTIP),

					/* Control buttons */
					NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, WidgetDimensions::unscaled.hsep_wide, 0),
						NWidget(WWT_PUSHTXTBTN, COLOUR_YELLOW, WID_AIA_START_STOP), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_START, STR_AI_ASSISTANT_START_TOOLTIP),
						NWidget(WWT_PUSHTXTBTN, COLOUR_YELLOW, WID_AIA_PAUSE_RESUME), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_PAUSE, STR_AI_ASSISTANT_PAUSE_TOOLTIP),
					EndContainer(),

					/* Mode dropdown */
					NWidget(WWT_DROPDOWN, COLOUR_YELLOW, WID_AIA_MODE_DROPDOWN), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_MODE_DROPDOWN, STR_AI_ASSISTANT_MODE_TOOLTIP),

					/* Mode-specific content: Automatic(0) or Assist(1) */
					NWidget(NWID_SELECTION, INVALID_COLOUR, WID_AIA_MODE_SELECTION),
						/* Sub-plane 0: Automatic - Category checkboxes */
						NWidget(NWID_VERTICAL), SetPIP(0, WidgetDimensions::unscaled.vsep_normal, 0),
							NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_LANDSCAPE), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_LANDSCAPE, STR_AI_ASSISTANT_CAT_LANDSCAPE_TOOLTIP),
							NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_VEHICLE_BUY), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_VEHICLE_BUY, STR_AI_ASSISTANT_CAT_VEHICLE_BUY_TOOLTIP),
							NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_MONEY), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_MONEY, STR_AI_ASSISTANT_CAT_MONEY_TOOLTIP),
							NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_VEHICLE_MGMT), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_VEHICLE_MGMT, STR_AI_ASSISTANT_CAT_VEHICLE_MGMT_TOOLTIP),
							NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_ROUTES), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_ROUTES, STR_AI_ASSISTANT_CAT_ROUTES_TOOLTIP),
							NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_OTHER), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_OTHER, STR_AI_ASSISTANT_CAT_OTHER_TOOLTIP),
						EndContainer(),

						/* Sub-plane 1: Assist - Source/Dest selection, cargo, build route */
						NWidget(NWID_VERTICAL), SetPIP(0, WidgetDimensions::unscaled.vsep_normal, 0),
							NWidget(WWT_PUSHTXTBTN, COLOUR_YELLOW, WID_AIA_SELECT_SOURCE), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_SELECT_SOURCE, STR_AI_ASSISTANT_SELECT_SOURCE_TOOLTIP),
							NWidget(WWT_EMPTY, INVALID_COLOUR, WID_AIA_SOURCE_LABEL), SetFill(1, 0), SetMinimalSize(250, 14),
							NWidget(WWT_PUSHTXTBTN, COLOUR_YELLOW, WID_AIA_SELECT_DEST), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_SELECT_DEST, STR_AI_ASSISTANT_SELECT_DEST_TOOLTIP),
							NWidget(WWT_EMPTY, INVALID_COLOUR, WID_AIA_DEST_LABEL), SetFill(1, 0), SetMinimalSize(250, 14),
							NWidget(WWT_DROPDOWN, COLOUR_YELLOW, WID_AIA_CARGO_DROPDOWN), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CARGO_NONE, STR_AI_ASSISTANT_CARGO_TOOLTIP),
							NWidget(WWT_DROPDOWN, COLOUR_YELLOW, WID_AIA_VEHICLE_DROPDOWN), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_VEHICLE_AUTO, STR_AI_ASSISTANT_VEHICLE_TOOLTIP),
							NWidget(WWT_PUSHTXTBTN, COLOUR_GREEN, WID_AIA_BUILD_ROUTE), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_BUILD_ROUTE, STR_AI_ASSISTANT_BUILD_ROUTE_TOOLTIP),
							NWidget(WWT_EMPTY, INVALID_COLOUR, WID_AIA_ASSIST_STATUS), SetFill(1, 0), SetMinimalSize(250, 28),
							NWidget(WWT_PUSHTXTBTN, COLOUR_ORANGE, WID_AIA_DESIGNATE_HUB), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_DESIGNATE_HUB, STR_AI_ASSISTANT_DESIGNATE_HUB_TOOLTIP),
							NWidget(WWT_EMPTY, INVALID_COLOUR, WID_AIA_HUB_LABEL), SetFill(1, 0), SetMinimalSize(250, 14),
						EndContainer(),
					EndContainer(),

					/* Status display */
					NWidget(WWT_EMPTY, INVALID_COLOUR, WID_AIA_STATUS), SetFill(1, 0), SetMinimalSize(250, 14),
				EndContainer(),
				NWidget(NWID_SPACER), SetFill(1, 1), SetResize(1, 1),
			EndContainer(),
		EndContainer(),

		/* Plane 1: Settings panel (shared by Vehicles/Behavior/Infrastructure tabs) */
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_MATRIX, COLOUR_GREY, WID_AIA_SETTINGS_PANEL), SetMinimalSize(300, 150), SetResize(1, 1), SetFill(1, 1), SetMatrixDataTip(1, 0), SetScrollbar(WID_AIA_SETTINGS_SCROLLBAR),
			NWidget(NWID_VSCROLLBAR, COLOUR_GREY, WID_AIA_SETTINGS_SCROLLBAR),
		EndContainer(),

		/* Plane 2: Log panel */
		NWidget(NWID_HORIZONTAL),
			NWidget(NWID_VERTICAL),
				NWidget(WWT_PANEL, COLOUR_GREY, WID_AIA_LOG_PANEL), SetMinimalSize(287, 100), SetResize(1, 1), SetScrollbar(WID_AIA_SCROLLBAR),
				EndContainer(),
				NWidget(NWID_HSCROLLBAR, COLOUR_GREY, WID_AIA_HSCROLLBAR),
			EndContainer(),
			NWidget(NWID_VSCROLLBAR, COLOUR_GREY, WID_AIA_SCROLLBAR),
		EndContainer(),

		/* Plane 3: Routes panel */
		NWidget(NWID_HORIZONTAL),
			NWidget(WWT_MATRIX, COLOUR_GREY, WID_AIA_ROUTES_PANEL), SetMinimalSize(300, 150), SetResize(1, 1), SetFill(1, 1), SetMatrixDataTip(1, 0), SetScrollbar(WID_AIA_ROUTES_SCROLLBAR),
			NWidget(NWID_VSCROLLBAR, COLOUR_GREY, WID_AIA_ROUTES_SCROLLBAR),
		EndContainer(),
	EndContainer(),

	/* Resize box at the bottom */
	NWidget(NWID_HORIZONTAL),
		NWidget(NWID_SPACER), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_RESIZEBOX, COLOUR_GREY),
	EndContainer(),
};

static WindowDesc _ai_assistant_desc(
	WDP_AUTO, "ai_assistant", 420, 450,
	WC_AI_ASSISTANT, WC_NONE,
	{},
	_nested_ai_assistant_widgets
);

/* static */ void AIAssistant::ShowWindow()
{
	AllocateWindowDescFront<AIAssistantWindow>(_ai_assistant_desc, 0);
}
