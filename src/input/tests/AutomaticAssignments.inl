// Included inside the private InputManager::load fixture branch so these
// checks exercise the real allocator without opening physical device providers.
try
{
    class Source final : public ControllerBase
    {
    public:
        Source(std::string_view id, InputAPI::Type api) : ControllerBase(id, id), kind(api) {}
        InputAPI::Type api() const override { return kind; }
        std::string_view api_name() const override { return to_string(kind); }
        bool is_connected() override { return live; }
        ControllerState raw_state() override
        {
            ControllerState state;
            state.buttons.SetButtonState(kWiimoteButton_A, live);
            return state;
        }
        bool live = false;
        InputAPI::Type kind;
    };
    class Provider final : public ControllerProviderBase
    {
    public:
        InputAPI::Type api() const override { return InputAPI::Wiimote; }
        std::vector<std::shared_ptr<ControllerBase>> get_controllers() override { return sources; }
        std::vector<std::shared_ptr<ControllerBase>> sources;
    };
    const auto require = [](bool pass, const char* reason) { if (!pass) throw std::runtime_error(reason); };
    m_auto_configure_enabled = true;
    m_profiles_loaded = true;
    unsigned orders = 0;
    for (const bool remote : {false, true})
    {
        std::array<unsigned, 4> order{0, 1, 2, 3};
        do
        {
            s_link_session.Clear();
            m_vpad.fill({}); m_wpad.fill({}); m_live_wpad_channels.fill({});
            for (size_t seat = 0; seat < kMaxController; ++seat)
            {
                m_auto_slots[seat].profiles = {};
                m_auto_slots[seat].handoff.Reset();
                m_auto_managed[seat] = false; m_auto_present[seat] = false;
            }
            auto physical = std::make_shared<VPADController>(0);
            m_vpad[0] = physical;
            if (remote) s_link_session.Reconcile(true, [] { return std::make_shared<VPADController>(0); });
            const auto activePad = get_controller(0);
            require(!remote || activePad != physical, "fixture did not reproduce the physical/streamed identity difference");
            auto provider = std::make_shared<Provider>();
            std::array<std::shared_ptr<Source>, 4> sources;
            for (unsigned i = 0; i < 4; ++i)
            {
                sources[i] = std::make_shared<Source>(fmt::format("remote-{}", i), InputAPI::Wiimote);
                provider->sources.push_back(sources[i]);
            }
            m_api_available[InputAPI::Wiimote] = {provider};
            for (unsigned arrival = 0; arrival < 4; ++arrival)
            {
                const auto before = m_wpad;
                sources[order[arrival]]->live = true;
                auto_configure_controllers(); reconcile_wpad_channels();
                require(get_controller(0) == activePad && m_vpad[0] == physical, "GamePad ownership changed");
                for (unsigned channel = 0; channel <= arrival; ++channel)
                {
                    const auto pad = get_wpad_controller(channel);
                    require(pad && pad->player_index() == channel + 1, "remote skipped a free Controller 2-5 slot");
                    require(pad->m_player_led_index.load() == channel, "player LEDs used the logical GamePad-inclusive slot");
                    require(pad->get_mapping_controller(WiimoteController::kButtonId_A) == sources[order[channel]], "A mapping reached the wrong remote");
                    sources[order[channel]]->update_state();
                    require(pad->is_a_down(), "native mapped A input did not reach the game-side controller");
                    if (channel < arrival) require(pad == before[channel], "an existing live player moved");
                }
                require(!get_controller(5) && !get_controller(6) && !get_controller(7), "automatic assignment leaked into Controller 6-8");
            }
            const auto assigned = m_wpad;
            sources[order[1]]->live = false;
            auto_configure_controllers(); reconcile_wpad_channels();
            require(!get_wpad_controller(1), "disconnected remote remained guest-connected");
            sources[order[1]]->live = true;
            auto_configure_controllers(); reconcile_wpad_channels();
            require(m_wpad == assigned, "physical reconnect moved existing players");
            s_link_session.Reconcile(false, [] { return std::shared_ptr<VPADController>{}; });
            auto_configure_controllers(); reconcile_wpad_channels();
            require(m_wpad == assigned && m_vpad[0] == physical, "Double Shot disconnect changed Wii Remote slots");
            if (remote)
            {
                s_link_session.Reconcile(true, [] { return std::make_shared<VPADController>(0); });
                auto_configure_controllers(); reconcile_wpad_channels();
                require(m_wpad == assigned && get_controller(0) == activePad, "Double Shot reconnect changed player ownership");
            }
            ++orders;
        } while (std::next_permutation(order.begin(), order.end()));
    }
    // A live, already configured Pro player must keep its seat/channel. The
    // first and second new remotes take the next holes, not Controller 6.
    s_link_session.Clear();
    m_vpad.fill({}); m_wpad.fill({}); m_live_wpad_channels.fill({});
    for (size_t seat = 0; seat < kMaxController; ++seat)
    {
        m_auto_slots[seat].profiles = {}; m_auto_slots[seat].handoff.Reset();
        m_auto_managed[seat] = false; m_auto_present[seat] = false;
    }
    m_vpad[0] = std::make_shared<VPADController>(0);
    s_link_session.Reconcile(true, [] { return std::make_shared<VPADController>(0); });
    auto pro = std::dynamic_pointer_cast<WPADController>(ControllerFactory::CreateEmulatedController(1, EmulatedController::Pro));
    auto proSource = std::make_shared<Source>("existing-pro", InputAPI::XInput);
    proSource->live = true; pro->add_controller(proSource); m_wpad[0] = pro;
    reconcile_wpad_channels();
    auto provider = std::make_shared<Provider>();
    for (unsigned i = 0; i < 2; ++i)
    {
        auto source = std::make_shared<Source>(fmt::format("extra-{}", i), InputAPI::Wiimote);
        source->live = true; provider->sources.push_back(source);
    }
    m_api_available[InputAPI::Wiimote] = {provider};
    auto_configure_controllers(); reconcile_wpad_channels();
    require(get_controller(1) == pro && get_wpad_controller(0) == pro, "existing Pro player was replaced or moved");
    require(get_controller(2) && get_controller(3) && !get_controller(5), "second remote skipped the next available slot");
    proSource->update_state();
    require(!proSource->get_state().buttons.GetButtonState(kWiimoteButton_A), "non-Wiimote calibration changed");
    s_assignment_fixture_passed = true;
    std::fprintf(stderr, "PASS actual automatic allocator: %u arrival orders, Double Shot on/off, Controller 2-5, four WPAD channels, A held on connect, LEDs and reconnect; existing Pro player preserved; no physical providers opened\n", orders);
}
catch (const std::exception& error)
{
    s_assignment_fixture_passed = false;
    std::fprintf(stderr, "FAIL actual automatic allocator: %s\n", error.what());
}
