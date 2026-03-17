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

	/* Tab buttons. */
	WID_AIA_TAB_GENERAL,         ///< General tab button.
	WID_AIA_TAB_VEHICLES,        ///< Vehicles tab button.
	WID_AIA_TAB_BEHAVIOR,        ///< Behavior tab button.
	WID_AIA_TAB_INFRASTRUCTURE,  ///< Infrastructure tab button.
	WID_AIA_TAB_LOG,             ///< Log tab button.
	WID_AIA_TAB_SELECTION,       ///< Stacked selection for tab content.

	/* Settings panel. */
	WID_AIA_SETTINGS_PANEL,      ///< Scrollable settings list panel.
	WID_AIA_SETTINGS_SCROLLBAR,  ///< Vertical scrollbar for settings panel.
	WID_AIA_SETTING_DROPDOWN,    ///< Dropdown for labeled setting values.

	/* Assist mode widgets. */
	WID_AIA_MODE_DROPDOWN,       ///< Mode selector dropdown (Automatic/Assist).
	WID_AIA_MODE_SELECTION,      ///< NWID_SELECTION for mode-specific content.
	WID_AIA_SELECT_SOURCE,       ///< "Select Source" button for map selection.
	WID_AIA_SELECT_DEST,         ///< "Select Destination" button for map selection.
	WID_AIA_SOURCE_LABEL,        ///< Label showing selected source industry.
	WID_AIA_DEST_LABEL,          ///< Label showing selected destination industry.
	WID_AIA_CARGO_DROPDOWN,      ///< Cargo type dropdown for assist mode.
	WID_AIA_VEHICLE_DROPDOWN,    ///< Vehicle type dropdown for assist mode.
	WID_AIA_BUILD_ROUTE,         ///< "Build Route" submit button.
	WID_AIA_ASSIST_STATUS,       ///< Assist mode status text.
	WID_AIA_DESIGNATE_HUB,      ///< "Designate Iron Works Hub" button for map selection.
	WID_AIA_HUB_LABEL,          ///< Label showing designated hub industry.

	/* Routes tab widgets. */
	WID_AIA_TAB_ROUTES,          ///< Routes tab button.
	WID_AIA_ROUTES_PANEL,        ///< Scrollable routes list panel.
	WID_AIA_ROUTES_SCROLLBAR,    ///< Vertical scrollbar for routes panel.
};

#endif /* WIDGETS_AI_ASSISTANT_WIDGET_H */
