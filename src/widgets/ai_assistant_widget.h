/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ai_assistant_widget.h Types related to the AI assistant widgets. */

#ifndef WIDGETS_AI_ASSISTANT_WIDGET_H
#define WIDGETS_AI_ASSISTANT_WIDGET_H

/** Widgets of the #AIAssistantWindow class. */
enum AIAssistantWidgets : WidgetID {
	WID_AIA_BACKGROUND,          ///< Background panel.
	WID_AIA_AI_DROPDOWN,         ///< Dropdown to select which AI to use.
	WID_AIA_START_STOP,          ///< Start/Stop toggle button.
	WID_AIA_PAUSE_RESUME,        ///< Pause/Resume toggle button.
	WID_AIA_CAT_LANDSCAPE,       ///< Checkbox: allow landscape construction.
	WID_AIA_CAT_VEHICLE_BUY,     ///< Checkbox: allow vehicle construction.
	WID_AIA_CAT_MONEY,           ///< Checkbox: allow money management.
	WID_AIA_CAT_VEHICLE_MGMT,    ///< Checkbox: allow vehicle management.
	WID_AIA_CAT_ROUTES,          ///< Checkbox: allow route management.
	WID_AIA_CAT_OTHER,           ///< Checkbox: allow other management.
	WID_AIA_STATUS,              ///< Status text display.
	WID_AIA_LOG_PANEL,           ///< Log output panel.
	WID_AIA_SCROLLBAR,           ///< Vertical scrollbar for the log panel.
	WID_AIA_HSCROLLBAR,          ///< Horizontal scrollbar for the log panel.
};

#endif /* WIDGETS_AI_ASSISTANT_WIDGET_H */
