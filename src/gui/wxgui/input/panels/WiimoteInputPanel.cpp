#include "wxgui/input/panels/WiimoteInputPanel.h"

#include <wx/button.h>
#include <wx/gbsizer.h>
#include <wx/stattext.h>
#include <wx/statline.h>
#include <wx/textctrl.h>
#include <wx/slider.h>
#include <wx/checkbox.h>

#include "wxgui/helpers/wxControlObject.h"
#include "input/emulated/WiimoteController.h"
#include "wxgui/helpers/wxHelpers.h"
#include "wxgui/components/wxInputDraw.h"
#include "input/api/Wiimote/NativeWiimoteController.h"

constexpr WiimoteController::ButtonId g_kFirstColumnItems[] =
{
	WiimoteController::kButtonId_A, WiimoteController::kButtonId_B, WiimoteController::kButtonId_1, WiimoteController::kButtonId_2, WiimoteController::kButtonId_Plus, WiimoteController::kButtonId_Minus, WiimoteController::kButtonId_Home
};

constexpr WiimoteController::ButtonId g_kSecondColumnItems[] =
{
	WiimoteController::kButtonId_Up, WiimoteController::kButtonId_Down, WiimoteController::kButtonId_Left, WiimoteController::kButtonId_Right
};

constexpr WiimoteController::ButtonId g_kThirdColumnItems[] =
{
	WiimoteController::kButtonId_Nunchuck_C, WiimoteController::kButtonId_Nunchuck_Z,
	WiimoteController::kButtonId_None,
	WiimoteController::kButtonId_Nunchuck_Up,WiimoteController::kButtonId_Nunchuck_Down,WiimoteController::kButtonId_Nunchuck_Left,WiimoteController::kButtonId_Nunchuck_Right
};

WiimoteInputPanel::WiimoteInputPanel(wxWindow* parent)
	: InputPanel(parent)
{
	auto bold_font = GetFont();
	bold_font.MakeBold();

	auto* main_sizer = new wxBoxSizer(wxVERTICAL);
    auto* horiz_main_sizer = new wxBoxSizer(wxHORIZONTAL);

    auto* extensions_sizer = new wxBoxSizer(wxHORIZONTAL);
    horiz_main_sizer->Add(extensions_sizer, wxSizerFlags(0).Align(wxALIGN_CENTER_VERTICAL));

    extensions_sizer->Add(new wxStaticText(this, wxID_ANY, _("Extensions:")));
    extensions_sizer->AddSpacer(10);

	m_motion_plus = new wxCheckBox(this, wxID_ANY, _("MotionPlus"));
	m_motion_plus->Bind(wxEVT_CHECKBOX, &WiimoteInputPanel::on_extension_change, this);
	extensions_sizer->Add(m_motion_plus);

	m_nunchuck = new wxCheckBox(this, wxID_ANY, _("Nunchuck"));
	m_nunchuck->Bind(wxEVT_CHECKBOX, &WiimoteInputPanel::on_extension_change, this);
	extensions_sizer->Add(m_nunchuck);

	m_classic = new wxCheckBox(this, wxID_ANY, _("Classic"));
	m_classic->Bind(wxEVT_CHECKBOX, &WiimoteInputPanel::on_extension_change, this);
	m_classic->Hide();
	extensions_sizer->Add(m_classic);

	main_sizer->Add(horiz_main_sizer, 0, wxEXPAND | wxALL, 5);
 auto* gyro_row=new wxBoxSizer(wxHORIZONTAL);
 m_gyro=new wxCheckBox(this,wxID_ANY,"Gyro pointer (SDL)"); m_gyro->SetValue(true); m_gyro->SetToolTip("Use the SDL controller gyro directly as a Wii Remote IR pointer. Enable motion in controller settings for acceleration and MotionPlus.");
 gyro_row->Add(m_gyro,0,wxALL|wxALIGN_CENTER_VERTICAL,3);
 gyro_row->Add(new wxStaticText(this,wxID_ANY,"R3: center | L3: sideways"),0,wxALL|wxALIGN_CENTER_VERTICAL,3);
 gyro_row->Add(new wxStaticText(this,wxID_ANY,"IR speed"),0,wxALL|wxALIGN_CENTER_VERTICAL,3);
 m_gyro_speed=new wxSlider(this,wxID_ANY,100,25,300);
 m_gyro_speed->SetToolTip("IR pointer aiming speed only. Does not amplify shake or swing gestures.");
 gyro_row->Add(m_gyro_speed,1,wxALL|wxEXPAND,3);
 main_sizer->Add(gyro_row,0,wxEXPAND);
 auto* deadzone_row=new wxBoxSizer(wxHORIZONTAL);
 deadzone_row->Add(new wxStaticText(this,wxID_ANY,"Gyro pointer deadzone"),0,wxALL|wxALIGN_CENTER_VERTICAL,3);
 m_gyro_deadzone=new wxSlider(this,wxID_ANY,0,0,GyroPointerMath::maxDeadzone);
 m_gyro_deadzone->SetToolTip("Ignore tiny pointer rotations below this angular speed. 0 disables the filter. Start at 0.5 degrees/s. Does not affect Wii Remote motion or MotionPlus.");
 deadzone_row->Add(m_gyro_deadzone,1,wxALL|wxEXPAND,3);
 m_deadzone_value=new wxStaticText(this,wxID_ANY,"0.0 deg/s");
 m_deadzone_value->SetMinSize(m_deadzone_value->GetBestSize());
 deadzone_row->Add(m_deadzone_value,0,wxALL|wxALIGN_CENTER_VERTICAL,3);
 m_gyro_deadzone->Bind(wxEVT_SLIDER,[this](wxCommandEvent&){
     update_deadzone_label();
     if(auto wiimote=m_deadzone_controller.lock())
         wiimote->set_pointer_deadzone(m_gyro_deadzone->GetValue());
 });
 main_sizer->Add(deadzone_row,0,wxEXPAND);
 auto* motion_row=new wxBoxSizer(wxHORIZONTAL);
 motion_row->Add(new wxStaticText(this,wxID_ANY,"Motion / shake sensitivity"),0,wxALL|wxALIGN_CENTER_VERTICAL,3);
 m_motion_sensitivity=new wxSlider(this,wxID_ANY,WiimoteMotionSensitivity::normal,WiimoteMotionSensitivity::minimum,WiimoteMotionSensitivity::maximum);
 m_motion_sensitivity->SetLineSize(5);
 m_motion_sensitivity->SetPageSize(25);
 m_motion_sensitivity->SetToolTip("Amplify acceleration and gyro velocity for SDL Wii Remote swings and shakes. 100% is unchanged; try 150-200%. Does not affect the pointer or static tilt. Enable Use motion in controller settings.");
 motion_row->Add(m_motion_sensitivity,1,wxALL|wxEXPAND,3);
 m_motion_sensitivity_value=new wxStaticText(this,wxID_ANY,"100%");
 m_motion_sensitivity_value->SetMinSize(m_motion_sensitivity_value->GetBestSize());
 motion_row->Add(m_motion_sensitivity_value,0,wxALL|wxALIGN_CENTER_VERTICAL,3);
 m_motion_sensitivity->Bind(wxEVT_SLIDER,[this](wxCommandEvent&){
     update_motion_sensitivity_label();
     if(auto wiimote=m_deadzone_controller.lock())
         wiimote->set_motion_sensitivity(m_motion_sensitivity->GetValue());
 });
 main_sizer->Add(motion_row,0,wxEXPAND);
 m_hold_edges=new wxCheckBox(this,wxID_ANY,"Keep gyro pointer visible at edges");
 m_hold_edges->SetValue(true);
 m_hold_edges->SetToolTip("Keep the virtual IR pointer visible when aiming beyond screen edges. Disable for normal off-screen tracking loss.");
 main_sizer->Add(m_hold_edges,0,wxALL,3);
 auto* invert_row=new wxBoxSizer(wxHORIZONTAL);
 m_correct_axes=new wxCheckBox(this,wxID_ANY,"Correct motion axes"); m_correct_axes->SetValue(true);
 m_correct_axes->SetToolTip("Use the corrected Wii Remote coordinate mapping for SDL motion. Disable to compare stock CemuX upright motion.");
 invert_row->Add(m_correct_axes,0,wxALL,3);
 const char* labels[]={"Invert pitch","Invert roll","Invert yaw","Invert IR X","Invert IR Y"};
 for(unsigned i=0;i<5;++i){m_invert[i]=new wxCheckBox(this,wxID_ANY,labels[i]);invert_row->Add(m_invert[i],0,wxALL,3);}
 main_sizer->Add(invert_row,0,wxEXPAND);
	main_sizer->Add(new wxStaticLine(this), 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, 5);

	m_item_sizer = new wxGridBagSizer();

	sint32 row = 0;
	sint32 column = 0;
	for (const auto& id : g_kFirstColumnItems)
	{
		row++;
		add_button_row(row, column, id);
	}

	m_item_sizer->Add(new wxStaticLine(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVERTICAL), wxGBPosition(0, column + 2), wxGBSpan(11, 1), wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 5);

	//////////////////////////////////////////////////////////////////

	row = 0;
	column += 3;

	auto text = new wxStaticText(this, wxID_ANY, _("D-pad"));
	text->SetFont(bold_font);
	m_item_sizer->Add(text, wxGBPosition(row, column), wxGBSpan(1, 3), wxALL | wxEXPAND, 5);

	for (const auto& id : g_kSecondColumnItems)
	{
		row++;
		add_button_row(row, column, id);
	}

	row = 8;
	// Volume
	text = new wxStaticText(this, wxID_ANY, _("Volume"));
	m_volume_label = text;
	text->Disable();
	m_item_sizer->Add(text, wxGBPosition(row, column), wxDefaultSpan, wxALL, 5);

	m_volume = new wxSlider(this, wxID_ANY, 0, 0, 100);
	m_volume->Disable();
	m_item_sizer->Add(m_volume, wxGBPosition(row, column + 1), wxDefaultSpan, wxTOP | wxBOTTOM | wxEXPAND, 5);

	const auto volume_text = new wxStaticText(this, wxID_ANY, wxString::Format("%d%%", 0));
	m_volume_text = volume_text;
	volume_text->Disable();
	m_item_sizer->Add(volume_text, wxGBPosition(row, column + 2), wxDefaultSpan, wxALL, 5);
	m_volume->Bind(wxEVT_SLIDER, &WiimoteInputPanel::on_volume_change, this, wxID_ANY, wxID_ANY, new wxControlObject(volume_text));
	row++;

	m_item_sizer->Add(new wxStaticLine(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVERTICAL), wxGBPosition(0, column + 3), wxGBSpan(11, 1), wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 5);

	//////////////////////////////////////////////////////////////////

	row = 0;
	column += 4;

	text = new wxStaticText(this, wxID_ANY, _("Nunchuck"));
	text->SetFont(bold_font);
	m_item_sizer->Add(text, wxGBPosition(row, column), wxGBSpan(1, 3), wxALL | wxEXPAND, 5);

	for (const auto& id : g_kThirdColumnItems)
	{
		row++;
		if (id == WiimoteController::kButtonId_None)
			continue;

		m_item_sizer->Add(
			new wxStaticText(this, wxID_ANY, wxGetTranslation(wxString::FromUTF8(WiimoteController::get_button_name(id)))),
			wxGBPosition(row, column),
			wxDefaultSpan,
			wxALL | wxALIGN_CENTER_VERTICAL, 5);

		auto* text_ctrl = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL | wxTE_PROCESS_ENTER | wxTE_PROCESS_TAB);
		text_ctrl->SetClientData((void*)id);
		text_ctrl->SetMinSize(wxSize(150, -1));
		text_ctrl->SetEditable(false);
		text_ctrl->SetBackgroundColour(kKeyColourNormalMode);
		bind_hotkey_events(text_ctrl);
		text_ctrl->Enable(m_nunchuck->GetValue());
		m_item_sizer->Add(text_ctrl, wxGBPosition(row, column + 1), wxDefaultSpan, wxALL | wxEXPAND, 5);

		m_nunchuck_items.push_back(text_ctrl);
	}


	// input drawer
	m_draw = new wxInputDraw(this, wxID_ANY, wxDefaultPosition, { 60, 60 });
	m_draw->Enable(m_nunchuck->GetValue());
	m_item_sizer->Add(5, 0, wxGBPosition(3, column + 3), wxDefaultSpan, wxTOP | wxBOTTOM | wxEXPAND | wxALIGN_CENTER, 5);
	m_item_sizer->Add(m_draw, wxGBPosition(3, column + 4), wxGBSpan(4, 1), wxTOP | wxBOTTOM | wxEXPAND | wxALIGN_CENTER, 5);

	m_nunchuck_items.push_back(m_draw);

	//////////////////////////////////////////////////////////////////

	main_sizer->Add(m_item_sizer, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 5);
	
	SetSizer(main_sizer);
	Layout();
}

void WiimoteInputPanel::add_button_row(sint32 row, sint32 column, const WiimoteController::ButtonId &button_id) {
	m_item_sizer->Add(
		new wxStaticText(this, wxID_ANY, wxGetTranslation(wxString::FromUTF8(WiimoteController::get_button_name(button_id)))),
		wxGBPosition(row, column),
		wxDefaultSpan,
		wxALL | wxALIGN_CENTER_VERTICAL, 5);

	auto* text_ctrl = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL | wxTE_PROCESS_ENTER | wxTE_PROCESS_TAB);
	text_ctrl->SetClientData((void*)button_id);
	text_ctrl->SetMinSize(wxSize(150, -1));
	text_ctrl->SetEditable(false);
	text_ctrl->SetBackgroundColour(kKeyColourNormalMode);
	bind_hotkey_events(text_ctrl);
	m_item_sizer->Add(text_ctrl, wxGBPosition(row, column + 1), wxDefaultSpan, wxALL | wxEXPAND, 5);
}

void WiimoteInputPanel::set_active_device_type(WPADDeviceType type)
{
	m_device_type = type;

	m_motion_plus->SetValue(type == kWAPDevMPLS || type == kWAPDevMPLSFreeStyle || type == kWAPDevMPLSClassic);
	switch(type)
	{
	case kWAPDevFreestyle: 
	case kWAPDevMPLSFreeStyle:
		m_nunchuck->SetValue(true);
		m_classic->SetValue(false);
		for (const auto& item : m_nunchuck_items)
		{
			item->Enable(true);
		}
		break;

	case kWAPDevClassic: 
	case kWAPDevMPLSClassic:
		m_nunchuck->SetValue(false);
		m_classic->SetValue(true);
		for (const auto& item : m_nunchuck_items)
		{
			item->Enable(false);
		}
		break;

	default:
		m_nunchuck->SetValue(false);
		m_classic->SetValue(false);
		for (const auto& item : m_nunchuck_items)
		{
			item->Enable(false);
		}
	}
}

void WiimoteInputPanel::on_volume_change(wxCommandEvent& event)
{
	if (const auto native = m_speaker_controller.lock())
	{
		native->set_speaker_volume(WiimoteSpeaker::VolumeFromPercent(m_volume->GetValue()));
		m_volume_text->SetLabelText(wxString::Format("%d%%", m_volume->GetValue()));
	}
}

void WiimoteInputPanel::update_speaker_controls(const ControllerPtr& controller)
{
	const auto native = std::dynamic_pointer_cast<NativeWiimoteController>(controller);
	m_speaker_controller = native;
	m_volume->Enable(native != nullptr);
	m_volume_label->Enable(native != nullptr);
	m_volume_text->Enable(native != nullptr);
	const auto percent = native ? WiimoteSpeaker::VolumePercent(native->get_speaker_volume()) : 0;
	if (m_volume->GetValue() != percent) m_volume->SetValue(percent);
	m_volume_text->SetLabelText(wxString::Format("%d%%", percent));
}

void WiimoteInputPanel::on_extension_change(wxCommandEvent& event)
{
	if(m_motion_plus->GetValue() && m_nunchuck->GetValue())
		set_active_device_type(kWAPDevMPLSFreeStyle);
	else if(m_motion_plus->GetValue() && m_classic->GetValue())
		set_active_device_type(kWAPDevMPLSClassic);
	else if (m_motion_plus->GetValue())
		set_active_device_type(kWAPDevMPLS);
	else if (m_nunchuck->GetValue())
		set_active_device_type(kWAPDevFreestyle);
	else if (m_classic->GetValue())
		set_active_device_type(kWAPDevClassic);
	else 
		set_active_device_type(kWAPDevCore);
}

void WiimoteInputPanel::update_deadzone_label()
{
    m_deadzone_value->SetLabel(wxString::Format("%.1f deg/s",m_gyro_deadzone->GetValue()/10.0));
}

void WiimoteInputPanel::update_motion_sensitivity_label()
{
    m_motion_sensitivity_value->SetLabel(wxString::Format("%d%%",m_motion_sensitivity->GetValue()));
}

void WiimoteInputPanel::on_timer(const EmulatedControllerPtr& emulated_controller, const ControllerPtr& controller)
{
	update_speaker_controls(controller);
	if (emulated_controller)
	{
		const auto wiimote = std::dynamic_pointer_cast<WiimoteController>(emulated_controller);
		wxASSERT(wiimote);

		wiimote->set_device_type(m_device_type);
        wiimote->set_gyro_pointer(m_gyro->GetValue());
        wiimote->set_hold_pointer_edges(m_hold_edges->GetValue());
        wiimote->set_correct_motion_axes(m_correct_axes->GetValue());
        wiimote->set_pointer_speed(m_gyro_speed->GetValue());
        wiimote->set_pointer_deadzone(m_gyro_deadzone->GetValue());
        wiimote->set_motion_sensitivity(m_motion_sensitivity->GetValue());
        unsigned flags=0; for(unsigned i=0;i<5;++i) if(m_invert[i]->GetValue()) flags|=1u<<i;
        wiimote->set_corrections(flags);
	}

	InputPanel::on_timer(emulated_controller, controller);

	if (emulated_controller)
	{
		const auto axis = emulated_controller->get_axis();
		m_draw->SetAxisValue(axis);
	}
}

void WiimoteInputPanel::load_controller(const EmulatedControllerPtr& emulated_controller)
{
	InputPanel::load_controller(emulated_controller);
    m_deadzone_controller=std::dynamic_pointer_cast<WiimoteController>(emulated_controller);
	const auto sources = emulated_controller ? emulated_controller->controllers_snapshot() : std::vector<ControllerPtr>{};
	update_speaker_controls(sources.empty() ? ControllerPtr{} : sources.front());

	if (emulated_controller) {
		const auto wiimote = std::dynamic_pointer_cast<WiimoteController>(emulated_controller);
		wxASSERT(wiimote);
		set_active_device_type(wiimote->get_device_type());
        m_hold_edges->SetValue(wiimote->hold_pointer_edges());
        m_gyro_deadzone->SetValue(wiimote->pointer_deadzone());
        update_deadzone_label();
        m_motion_sensitivity->SetValue(wiimote->motion_sensitivity());
        update_motion_sensitivity_label();
        m_gyro->SetValue(wiimote->gyro_pointer()); m_correct_axes->SetValue(wiimote->correct_motion_axes()); m_gyro_speed->SetValue(wiimote->pointer_speed());
        for(unsigned i=0;i<5;++i) m_invert[i]->SetValue((wiimote->corrections()&(1u<<i))!=0);
	}
}
