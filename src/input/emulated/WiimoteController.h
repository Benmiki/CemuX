#pragma once

#include "input/emulated/WPADController.h"
#include "input/emulated/GyroPointerMath.h"
#include "input/emulated/WiimoteMotionSensitivity.h"
#include <algorithm>
#include <chrono>
#include <atomic>
#include <mutex>

class WiimoteController : public WPADController
{
	using base_type = WPADController;
public:
	enum ButtonId
	{
		kButtonId_None,

		kButtonId_A,
		kButtonId_B,
		kButtonId_1,
		kButtonId_2,

		kButtonId_Nunchuck_Z,
		kButtonId_Nunchuck_C,

		kButtonId_Plus,
		kButtonId_Minus,


		kButtonId_Up,
		kButtonId_Down,
		kButtonId_Left,
		kButtonId_Right,


		kButtonId_Nunchuck_Up,
		kButtonId_Nunchuck_Down,
		kButtonId_Nunchuck_Left,
		kButtonId_Nunchuck_Right,

		kButtonId_Home,

		kButtonId_Max,
	};

	WiimoteController(size_t player_index);

	Type type() const override { return Type::Wiimote; }
	WPADDeviceType get_device_type() const override;
	void set_device_type(WPADDeviceType device_type);

	bool is_mpls_attached() override;

	uint32 get_emulated_button_flag(uint32 id) const override;
	size_t get_highest_mapping_id() const override { return kButtonId_Max; }
	bool is_axis_mapping(uint64 mapping) const override { return mapping >= kButtonId_Nunchuck_Up && mapping <= kButtonId_Nunchuck_Right; }

	bool set_default_mapping(const std::shared_ptr<ControllerBase>& controller) override;

	glm::vec2 get_axis() const override;
	glm::vec2 get_rotation() const override;
	glm::vec2 get_trigger() const override;

	void load(const pugi::xml_node& node) override;
	void save(pugi::xml_node& node) override;
	
	static uint32 s_get_emulated_button_flag(uint32 id);

	static std::string_view get_button_name(ButtonId id);

	bool is_start_down() const override { return is_mapping_down(kButtonId_Plus); }
	bool is_left_down() const override { return is_mapping_down(kButtonId_Left); }
	bool is_right_down() const override { return is_mapping_down(kButtonId_Right); }
	bool is_up_down() const override { return is_mapping_down(kButtonId_Up); }
	bool is_down_down() const override { return is_mapping_down(kButtonId_Down); }
	bool is_a_down() const override { return is_mapping_down(kButtonId_A); }
	bool is_b_down() const override { return is_mapping_down(kButtonId_B); }
	bool is_home_down() const override { return is_mapping_down(kButtonId_Home); }

public:
 struct VirtualAim { bool active=false, visible=false; glm::vec2 pos{.5f,.5f}, previous{.5f,.5f}, horizon{1.f,0.f}; };
 VirtualAim update_virtual_aim(bool kpad=true);
 void update_orientation_toggle();
 uint32 orient_button(uint32 flag) const;
 std::shared_ptr<ControllerBase> virtual_sensor() const;
 bool virtual_pointer_available() const { return gyro_pointer() && bool(virtual_sensor()); }
 bool correct_motion_axes() const { return m_correct_axes.load(); }
 void set_correct_motion_axes(bool enabled) { m_correct_axes=enabled; }
 MotionSample virtual_report_sample(const std::shared_ptr<ControllerBase>& source) const;
 bool gyro_pointer() const { return m_gyro_pointer.load(); }
 void set_gyro_pointer(bool enabled) { if(m_gyro_pointer.exchange(enabled)!=enabled) m_recenter=true; }
 bool hold_pointer_edges() const { return m_hold_edges.load(); }
 void set_hold_pointer_edges(bool enabled) { m_hold_edges=enabled; }
 bool sideways() const { return m_sideways.load(); }
 unsigned corrections() const { return m_corrections.load(); }
 void set_corrections(unsigned flags) { m_corrections=flags & 31u; }
 int pointer_speed() const { return m_speed.load(); }
 void set_pointer_speed(int speed) { m_speed=std::clamp(speed,25,300); }
 int pointer_deadzone() const { return m_pointer_deadzone.load(); }
 void set_pointer_deadzone(int value) { m_pointer_deadzone=GyroPointerMath::clampDeadzone(value); }
 int motion_sensitivity() const { return m_motion_sensitivity.load(); }
 void set_motion_sensitivity(int value) { m_motion_sensitivity=WiimoteMotionSensitivity::clampPercent(value); }
private:
 std::atomic<bool> m_gyro_pointer{true}, m_correct_axes{true}, m_sideways{false}, m_recenter{true};
 std::atomic<bool> m_hold_edges{true};
 std::atomic<unsigned> m_corrections{0};
 std::atomic<int> m_speed{100};
 std::atomic<int> m_pointer_deadzone{0};
 std::atomic<int> m_motion_sensitivity{WiimoteMotionSensitivity::normal};
 std::mutex m_aim_mutex;
 bool m_center_held=false, m_toggle_held=false, m_ready=false;
 std::weak_ptr<ControllerBase> m_sensor;
 GyroPointerMath::Quaternion m_center{};
 GyroPointerMath::DeadzoneFilter m_pointer_filter{};
 glm::vec2 m_aim{.5f,.5f}, m_last_kpad_aim{.5f,.5f};
 std::chrono::steady_clock::time_point m_aim_time{};
	WPADDeviceType m_device_type = kWAPDevCore;
};
