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

#include "ai.hpp"
#include "ai_assistant.hpp"
#include "ai_config.hpp"
#include "ai_info.hpp"
#include "ai_instance.hpp"
#include "../script/script_gui.h"
#include "../script/api/script_log_types.hpp"

#include "table/strings.h"
#include "../widgets/ai_assistant_widget.h"

#include "../safeguards.h"

/** Window for controlling the AI Assistant. */
struct AIAssistantWindow : public Window {
	std::string selected_ai_name{}; ///< Name of the selected AI.
	int selected_ai_version = -1;   ///< Version of the selected AI (-1 = latest).
	Scrollbar *vscroll;              ///< Vertical scrollbar for log panel.
	Scrollbar *hscroll;              ///< Horizontal scrollbar for log panel.
	bool autoscroll = true;          ///< Autoscroll log to bottom.
	int last_vscroll_pos = 0;        ///< Last vertical scroll position (for autoscroll detection).

	AIAssistantWindow(WindowDesc &desc, WindowNumber window_number) : Window(desc)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_AIA_SCROLLBAR);
		this->hscroll = this->GetScrollbar(WID_AIA_HSCROLLBAR);
		this->hscroll->SetStepSize(10);
		this->FinishInitNested(window_number);

		/* If assistant is already active, pre-fill the selected AI. */
		const Company *c = Company::GetIfValid(_local_company);
		if (c != nullptr && c->ai_assistant_info != nullptr) {
			this->selected_ai_name = c->ai_assistant_info->GetName();
			this->selected_ai_version = c->ai_assistant_info->GetVersion();
		}

		this->OnInvalidateData();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		switch (widget) {
			case WID_AIA_AI_DROPDOWN:
				size.width = std::max(size.width, GetStringBoundingBox(GetString(STR_AI_ASSISTANT_NO_AI)).width + padding.width);
				break;

			case WID_AIA_LOG_PANEL:
				fill.height = resize.height = GetCharacterHeight(FS_NORMAL) + WidgetDimensions::scaled.vsep_normal;
				size.height = 10 * resize.height + WidgetDimensions::scaled.framerect.Vertical();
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
		this->UpdateLogScroll();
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
			fr.top += this->resize.step_height;
		}
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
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
		}
	}

	void OnDropdownSelect(WidgetID widget, int index, [[maybe_unused]] int click_result) override
	{
		if (widget != WID_AIA_AI_DROPDOWN) return;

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
	}

	void OnResize() override
	{
		this->vscroll->SetCapacityFromWidget(this, WID_AIA_LOG_PANEL, WidgetDimensions::scaled.framerect.Vertical());
		this->hscroll->SetCapacityFromWidget(this, WID_AIA_LOG_PANEL, WidgetDimensions::scaled.framerect.Horizontal());
	}

	void OnGameTick() override
	{
		/* Periodically refresh to update status display and log. */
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
	NWidget(WWT_PANEL, COLOUR_GREY, WID_AIA_BACKGROUND), SetResize(1, 0),
		NWidget(NWID_VERTICAL), SetPIP(0, WidgetDimensions::unscaled.vsep_wide, 0), SetPadding(WidgetDimensions::unscaled.sparse),
			/* AI Selection */
			NWidget(WWT_DROPDOWN, COLOUR_YELLOW, WID_AIA_AI_DROPDOWN), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_SELECT_AI, STR_AI_ASSISTANT_SELECT_AI_TOOLTIP),

			/* Control buttons */
			NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize), SetPIP(0, WidgetDimensions::unscaled.hsep_wide, 0),
				NWidget(WWT_PUSHTXTBTN, COLOUR_YELLOW, WID_AIA_START_STOP), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_START, STR_AI_ASSISTANT_START_TOOLTIP),
				NWidget(WWT_PUSHTXTBTN, COLOUR_YELLOW, WID_AIA_PAUSE_RESUME), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_PAUSE, STR_AI_ASSISTANT_PAUSE_TOOLTIP),
			EndContainer(),

			/* Category checkboxes */
			NWidget(NWID_VERTICAL), SetPIP(0, WidgetDimensions::unscaled.vsep_normal, 0),
				NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_LANDSCAPE), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_LANDSCAPE, STR_AI_ASSISTANT_CAT_LANDSCAPE_TOOLTIP),
				NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_VEHICLE_BUY), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_VEHICLE_BUY, STR_AI_ASSISTANT_CAT_VEHICLE_BUY_TOOLTIP),
				NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_MONEY), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_MONEY, STR_AI_ASSISTANT_CAT_MONEY_TOOLTIP),
				NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_VEHICLE_MGMT), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_VEHICLE_MGMT, STR_AI_ASSISTANT_CAT_VEHICLE_MGMT_TOOLTIP),
				NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_ROUTES), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_ROUTES, STR_AI_ASSISTANT_CAT_ROUTES_TOOLTIP),
				NWidget(WWT_TEXTBTN, COLOUR_YELLOW, WID_AIA_CAT_OTHER), SetFill(1, 0), SetStringTip(STR_AI_ASSISTANT_CAT_OTHER, STR_AI_ASSISTANT_CAT_OTHER_TOOLTIP),
			EndContainer(),

			/* Status display */
			NWidget(WWT_EMPTY, INVALID_COLOUR, WID_AIA_STATUS), SetFill(1, 0), SetMinimalSize(250, 14),
		EndContainer(),
	EndContainer(),
	/* Log panel with scrollbars */
	NWidget(NWID_HORIZONTAL),
		NWidget(NWID_VERTICAL),
			NWidget(WWT_PANEL, COLOUR_GREY, WID_AIA_LOG_PANEL), SetMinimalSize(287, 100), SetResize(1, 1), SetScrollbar(WID_AIA_SCROLLBAR),
			EndContainer(),
			NWidget(NWID_HSCROLLBAR, COLOUR_GREY, WID_AIA_HSCROLLBAR),
		EndContainer(),
		NWidget(NWID_VERTICAL),
			NWidget(NWID_VSCROLLBAR, COLOUR_GREY, WID_AIA_SCROLLBAR),
			NWidget(WWT_RESIZEBOX, COLOUR_GREY),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _ai_assistant_desc(
	WDP_AUTO, "ai_assistant", 350, 400,
	WC_AI_ASSISTANT, WC_NONE,
	{},
	_nested_ai_assistant_widgets
);

/* static */ void AIAssistant::ShowWindow()
{
	AllocateWindowDescFront<AIAssistantWindow>(_ai_assistant_desc, 0);
}
