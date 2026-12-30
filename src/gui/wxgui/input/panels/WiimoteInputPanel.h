#pragma once

#include "wxgui/input/panels/InputPanel.h"
#include "input/emulated/WiimoteController.h"
#include <wx/slider.h>

class wxCheckBox;
class wxGridBagSizer;
class wxInputDraw;
class wxStaticText;
class NativeWiimoteController;

class WiimoteInputPanel : public InputPanel
{
public:
	WiimoteInputPanel(wxWindow* parent);

	void on_timer(const EmulatedControllerPtr& emulated_controller, const ControllerPtr& controller) override;

	void load_controller(const EmulatedControllerPtr& emulated_controller) override;

private:
	wxInputDraw* m_draw;
 wxCheckBox* m_gyro;
 wxCheckBox* m_hold_edges;
 wxCheckBox* m_correct_axes;
 wxCheckBox* m_invert[5];
 wxSlider* m_gyro_speed;
 wxSlider* m_gyro_deadzone;
 wxSlider* m_motion_sensitivity;
 wxStaticText* m_motion_sensitivity_value;
 wxStaticText* m_deadzone_value;
 std::weak_ptr<WiimoteController> m_deadzone_controller;
 void update_deadzone_label();
 void update_motion_sensitivity_label();

	WPADDeviceType m_device_type = kWAPDevCore;
	void set_active_device_type(WPADDeviceType type);

	void on_volume_change(wxCommandEvent& event);
	void on_extension_change(wxCommandEvent& event);
    void on_pair_button(wxCommandEvent& event);

	wxGridBagSizer* m_item_sizer;

	wxCheckBox* m_nunchuck, * m_classic;
	wxCheckBox* m_motion_plus;

	wxSlider* m_volume;
	wxStaticText* m_volume_label;
	wxStaticText* m_volume_text;
	std::weak_ptr<NativeWiimoteController> m_speaker_controller;
	void update_speaker_controls(const ControllerPtr& controller);

	std::vector<wxWindow*> m_nunchuck_items;

	void add_button_row(sint32 row, sint32 column, const WiimoteController::ButtonId &button_id);
};




