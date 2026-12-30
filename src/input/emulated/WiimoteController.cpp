#include "input/emulated/WiimoteController.h"

#include "input/api/Controller.h"
#include "Cafe/HW/Latte/Core/LatteOverlay.h"
#ifdef HAS_SDL
#include <SDL3/SDL_gamepad.h>
#include "input/api/SDL/SDLController.h"
#endif
#include "input/api/Wiimote/NativeWiimoteController.h"

WiimoteController::WiimoteController(size_t player_index)
	: WPADController(player_index, kDataFormat_CORE_ACC_DPD)
{
}

void WiimoteController::set_device_type(WPADDeviceType device_type)
{
	if (m_device_type == device_type) return;
	m_device_type = device_type;
	m_data_format = get_default_data_format();
}

WPADDeviceType WiimoteController::get_device_type() const
{
	std::shared_lock lock(m_mutex);
	for (const auto& controller : m_controllers)
	{
		const auto wiimote = std::dynamic_pointer_cast<NativeWiimoteController>(controller);
		if (!wiimote)
			continue;
		if (!wiimote->is_connected())
			return kWAPDevNotFound;

		const bool motion_plus = wiimote->is_mpls_attached();
		switch (wiimote->get_extension())
		{
		case NativeWiimoteController::Nunchuck:
			return motion_plus ? kWAPDevMPLSFreeStyle : kWAPDevFreestyle;
		case NativeWiimoteController::Classic:
			return motion_plus ? kWAPDevMPLSClassic : kWAPDevClassic;
		case NativeWiimoteController::None:
		default:
			return motion_plus ? kWAPDevMPLS : kWAPDevCore;
		}
	}

	return m_device_type;
}

bool WiimoteController::is_mpls_attached()
{
	const auto device_type = get_device_type();
	return device_type == kWAPDevMPLS || device_type == kWAPDevMPLSClassic || device_type == kWAPDevMPLSFreeStyle;
}

uint32 WiimoteController::get_emulated_button_flag(uint32 id) const
{
	return s_get_emulated_button_flag(id);
}

bool WiimoteController::set_default_mapping(const std::shared_ptr<ControllerBase>& controller)
{
	std::vector<std::pair<uint64, uint64>> mapping;
	switch (controller->api())
	{
	case InputAPI::Wiimote: {
		mapping =
		{
			{kButtonId_A, kWiimoteButton_A},
			{kButtonId_B, kWiimoteButton_B},
			{kButtonId_1, kWiimoteButton_One},
			{kButtonId_2, kWiimoteButton_Two},

			{kButtonId_Home, kWiimoteButton_Home},

			{kButtonId_Plus, kWiimoteButton_Plus},
			{kButtonId_Minus, kWiimoteButton_Minus},

			{kButtonId_Up, kWiimoteButton_Up},
			{kButtonId_Down, kWiimoteButton_Down},
			{kButtonId_Left, kWiimoteButton_Left},
			{kButtonId_Right, kWiimoteButton_Right},

			{kButtonId_Nunchuck_Z, kWiimoteButton_Z},
			{kButtonId_Nunchuck_C, kWiimoteButton_C},

			{kButtonId_Nunchuck_Up, kAxisYP},
			{kButtonId_Nunchuck_Down, kAxisYN},
			{kButtonId_Nunchuck_Left, kAxisXN},
			{kButtonId_Nunchuck_Right, kAxisXP},
		};
	}
	}

	bool mapping_updated = false;
	std::for_each(mapping.cbegin(), mapping.cend(), [this, &controller, &mapping_updated](const auto& m)
		{
			if (m_mappings.find(m.first) == m_mappings.cend())
			{
				set_mapping(m.first, controller, m.second);
				mapping_updated = true;
			}
		});

	return mapping_updated;
}

glm::vec2 WiimoteController::get_axis() const
{
	std::shared_lock lock(m_mutex);
	for (const auto& controller : m_controllers)
	{
		const auto wiimote = std::dynamic_pointer_cast<NativeWiimoteController>(controller);
		if (!wiimote)
			continue;

		if (wiimote->get_extension() == NativeWiimoteController::Nunchuck)
		{
			const auto axis = wiimote->get_nunchuck_axis();
			return length(axis) > 1.0f ? normalize(axis) : axis;
		}
	}
	lock.unlock();

	const auto left = get_axis_value(kButtonId_Nunchuck_Left);
	const auto right = get_axis_value(kButtonId_Nunchuck_Right);

	const auto up = get_axis_value(kButtonId_Nunchuck_Up);
	const auto down = get_axis_value(kButtonId_Nunchuck_Down);

	glm::vec2 result;
	result.x = (left > right) ? -left : right;
	result.y = (up > down) ? up : -down;
	return result;
}

glm::vec2 WiimoteController::get_rotation() const
{
	return {};
}

glm::vec2 WiimoteController::get_trigger() const
{
	return {};
}

void WiimoteController::load(const pugi::xml_node& node)
{
	base_type::load(node);
 set_gyro_pointer(node.child("gyro_pointer").text().as_bool(true));
 set_hold_pointer_edges(node.child("gyro_hold_edges").text().as_bool(true));
 set_correct_motion_axes(node.child("correct_motion_axes").text().as_bool(true));
 set_corrections(node.child("gyro_corrections").text().as_uint(0));
 set_pointer_speed(node.child("gyro_speed").text().as_int(100));
 set_pointer_deadzone(node.child("gyro_pointer_deadzone").text().as_int(0));
 set_motion_sensitivity(node.child("motion_sensitivity_percent").text().as_int(WiimoteMotionSensitivity::normal));

	if (const auto value = node.child("device_type"))
		m_device_type = ConvertString<WPADDeviceType>(value.child_value());
}

void WiimoteController::save(pugi::xml_node& node)
{
	base_type::save(node);
 node.append_child("gyro_pointer").text().set(gyro_pointer());
 node.append_child("gyro_hold_edges").text().set(hold_pointer_edges());
 node.append_child("correct_motion_axes").text().set(correct_motion_axes());
 node.append_child("gyro_corrections").text().set(corrections());
 node.append_child("gyro_speed").text().set(pointer_speed());
 node.append_child("gyro_pointer_deadzone").text().set(pointer_deadzone());
 node.append_child("motion_sensitivity_percent").text().set(motion_sensitivity());

	node.append_child("device_type").append_child(pugi::node_pcdata).set_value(fmt::format("{}", (int)m_device_type).c_str());
}

uint32 WiimoteController::s_get_emulated_button_flag(uint32 id)
{
	switch (id)
	{
		case kButtonId_A:
			return kWPADButton_A;
		case kButtonId_B:
			return kWPADButton_B;
		case kButtonId_1:
			return kWPADButton_1;
		case kButtonId_2:
			return kWPADButton_2;

		case kButtonId_Plus:
			return kWPADButton_Plus;
		case kButtonId_Minus:
			return kWPADButton_Minus;
		case kButtonId_Home:
			return kWPADButton_Home;

		case kButtonId_Up:
			return kWPADButton_Up;
		case kButtonId_Down:
			return kWPADButton_Down;
		case kButtonId_Left:
			return kWPADButton_Left;
		case kButtonId_Right:
			return kWPADButton_Right;

		case kButtonId_Nunchuck_Z:
			return kWPADButton_Z;
		case kButtonId_Nunchuck_C:
			return kWPADButton_C;
	}

	return 0;
}

std::string_view WiimoteController::get_button_name(ButtonId id)
{
	switch (id)
	{
	case kButtonId_A: return "A";
	case kButtonId_B: return "B";
	case kButtonId_1: return "1";
	case kButtonId_2: return "2";

	case kButtonId_Home: return TR_NOOP("home");
	case kButtonId_Plus: return "+";
	case kButtonId_Minus: return "-";

	case kButtonId_Up: return TR_NOOP("up");
	case kButtonId_Down: return TR_NOOP("down");
	case kButtonId_Left: return TR_NOOP("left");
	case kButtonId_Right: return TR_NOOP("right");

	case kButtonId_Nunchuck_Z: return "Z";
	case kButtonId_Nunchuck_C: return "C";

	case kButtonId_Nunchuck_Up: return TR_NOOP("up");
	case kButtonId_Nunchuck_Down: return TR_NOOP("down");
	case kButtonId_Nunchuck_Left: return TR_NOOP("left");
	case kButtonId_Nunchuck_Right: return TR_NOOP("right");

	default:
		return "";
	}
}



std::shared_ptr<ControllerBase> WiimoteController::virtual_sensor() const
{
 std::shared_lock lock(m_mutex);
 for(const auto& c:m_controllers) if(c->api()==InputAPI::Wiimote) return {};
 for(const auto& c:m_controllers) if(c->api()==InputAPI::SDLController && c->is_connected() && c->has_motion()) return c;
 return {};
}
MotionSample WiimoteController::virtual_report_sample(const std::shared_ptr<ControllerBase>& source) const
{
 auto sample=source->get_motion_sample();
#ifdef HAS_SDL
 if (auto sdl=std::dynamic_pointer_cast<SDLController>(source))
 {
     sample=sdl->get_virtual_remote_motion_sample();
     // WPAD/KPAD get this boosted copy; update_virtual_aim still reads the
     // original sensor sample, so changing sensitivity cannot move the pointer.
     if (sdl->use_motion())
         sample=WiimoteMotionSensitivity::apply(sample,motion_sensitivity());
 }
#endif
 auto flags=corrections();
 sample.applyWiimoteOrientation(sideways(),flags&1,flags&2,flags&4);
 return sample;
}
WiimoteController::VirtualAim WiimoteController::update_virtual_aim(bool kpad)
{
 auto source=gyro_pointer()?virtual_sensor():nullptr;
 std::lock_guard lock(m_aim_mutex);
 if(!source) { m_ready=false; m_sensor.reset(); m_center_held=false; return {}; }
 bool center=false;
#ifdef HAS_SDL
 center=source->get_state().buttons.GetButtonState(SDL_GAMEPAD_BUTTON_RIGHT_STICK);
#endif
 if(m_recenter.exchange(false) || (center&&!m_center_held) || m_sensor.lock()!=source) m_ready=false;
 m_sensor=source; m_center_held=center;
 auto sample=source->get_motion_sample();
 float q[4]{}; sample.getQuaternion(q);
 GyroPointerMath::Quaternion pose{q[0],q[1],q[2],q[3]};
 if(!GyroPointerMath::normalize(pose)) return {true,false,m_aim,m_aim};
 auto now=std::chrono::steady_clock::now();
 float dt=std::clamp(std::chrono::duration<float>(now-m_aim_time).count(),0.f,.05f); m_aim_time=now;
 if(!m_ready) {m_center=pose; m_pointer_filter.reset(pose,pointer_deadzone()); m_ready=true; m_aim=m_last_kpad_aim={.5f,.5f}; return {true,true,m_aim,m_aim};}
 float gyro[3]{}; sample.getGyrometer(gyro);
 const auto pointer_pose=m_pointer_filter.update(pose,{gyro[0],gyro[1],gyro[2]},pointer_deadzone());
 auto flags=corrections();
 auto aim=GyroPointerMath::project(m_center,pointer_pose,pointer_speed(),pointer_speed(),flags&8,flags&16);
 auto previous=m_last_kpad_aim;
 m_aim+=(glm::vec2(aim.point.x,aim.point.y)-m_aim)*(1.f-std::exp(-dt/.025f));
 if(kpad) m_last_kpad_aim=m_aim;
 return {true,GyroPointerMath::trackingVisible(aim,{m_aim.x,m_aim.y},hold_pointer_edges()),m_aim,previous,glm::vec2(aim.horizon.x,aim.horizon.y)};
}
void WiimoteController::update_orientation_toggle()
{
 auto source=virtual_sensor(); bool down=false;
#ifdef HAS_SDL
 if(source) down=source->get_state().buttons.GetButtonState(SDL_GAMEPAD_BUTTON_LEFT_STICK);
#endif
 std::lock_guard lock(m_aim_mutex);
 if(down&&!m_toggle_held) { bool next=!sideways(); m_sideways=next; m_recenter=true; LatteOverlay_pushNotification(fmt::format("Wii Remote {}: {}",player_index()+1,next?"Sideways":"Upright"),2500); }
 if(!source && sideways()) { m_sideways=false; m_recenter=true; }
 m_toggle_held=down;
}
uint32 WiimoteController::orient_button(uint32 flag) const
{
 if(!sideways() || !virtual_sensor()) return flag;
 const auto dev=get_device_type();
 if(dev==kWAPDevClassic || dev==kWAPDevMPLSClassic) return flag;
 switch(flag) {
 case kWPADButton_Up:return kWPADButton_Right;
 case kWPADButton_Right:return kWPADButton_Down;
 case kWPADButton_Down:return kWPADButton_Left;
 case kWPADButton_Left:return kWPADButton_Up;
 default:return flag;
 }
}
