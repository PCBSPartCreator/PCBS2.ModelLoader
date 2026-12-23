    // Our fans copy how far the base part's rotators have turned, so the game decides speed and direction.
    struct Spinner
    {
        void* ours, * rotator, * root, * fan;
        float start[4];     // the rotator's rotation relative to the part when we swapped it
        bool own = false;               // case fans: our rotor rides on the game's rotator (PCBS1 spin)
        void* samples[2] = {};
        float previousAngle = 0;
        bool nativeBound = false, streamLogged = false;
        void* centre = nullptr;
        FanTelemetry::Gate gate{};
        ULONGLONG checkAt=0;
        float factor = 1, before[4] = { 0, 0, 0, 1 }, turned[4] = { 0, 0, 0, 1 };     // FanSpeed of the model
    };
    std::vector<Spinner> g_spinners;

    bool RotationInPart(void* rotator, void* root, float* out)
    {
        void* own = Call(m_getRotation, rotator), * part = Call(m_getRotation, root);
        if (!own || !part)
            return false;
        Relative(&At<float>(part, 0x10), &At<float>(own, 0x10), out);
        return true;
    }

    void UpdateSpinners()
    {
        const auto tick=GetTickCount64();
        if(g_config.diagnostics)UpdateReferences(tick);
        for (size_t i = 0; i < g_spinners.size();)
        {
            Spinner& s = g_spinners[i];
            // A part that is gone (a shop preview, say) takes its objects along: drop it before touching any of them,
            // or the call throws and the whole scan stops for the rest of the game.
            // The game rotates bound rotors. Only poll for destruction and diagnostics.
            if(s.own && s.nativeBound){
                if(tick<s.checkAt){++i;continue;}
                s.checkAt=tick+(g_config.diagnostics?200:1000);
            }
            void* rotation=Call(m_getRotation,s.rotator);
            if (!rotation)
            {
                g_spinners.erase(g_spinners.begin() + i);
                continue;
            }
            if(s.nativeBound && g_config.diagnostics)ObserveFan(s.fan,s.gate,tick,"import");
            if (g_config.diagnostics && s.nativeBound && !s.streamLogged && At<void*>(s.fan,g_native.stream))
            {
                s.streamLogged=true;
                Log("[Native] AdditionalMesh observed for fan %p",s.fan);
            }
            // At high speed the game blurs the blades and barely turns the rotator, which would leave our
            // fans standing. Without its blade list it keeps turning this part's rotators normally.
            if (!s.nativeBound && f_blurData >= 0 && f_blades >= 0)
                if (void* blur = At<void*>(s.fan, f_blurData))
                    if (At<void*>(blur, f_blades))
                        At<void*>(blur, f_blades) = nullptr;
            if (s.samples[0] && s.samples[1] && f_speed >= 0 && f_defaultSpeed >= 0)
            {
                const float angle = FanMotion::Degrees(At<float>(s.fan, f_speed), At<float>(s.fan, f_defaultSpeed));
                if (angle != s.previousAngle)
                {
                    const float half = angle * 3.14159265f / 360;
                    const float scale = angle > 0 ? 1.0f : 0.0f;
                    float size[] = { scale, scale, scale };
                    for (int j = 0; j < 2; ++j)
                    {
                        float turn[] = { 0, 0, (j ? -1 : 1) * sinf(half), cosf(half) };
                        void* turnArgs[] = { turn }, * sizeArgs[] = { size };
                        Invoke(m_setLocalRotation, s.samples[j], turnArgs);
                        Invoke(m_setLocalScale, s.samples[j], sizeArgs);
                    }
                    s.previousAngle = angle;
                }
            }
            if (s.own)
            {
                ++i;
                continue;   // rides on their rotor already
            }
            float now[4], delta[4];
            const float undo[4] = { -s.start[0], -s.start[1], -s.start[2], s.start[3] };
            void* rootRotation=Call(m_getRotation,s.root);
            bool alive = rootRotation!=nullptr;
            if (alive)
            {
                Relative(&At<float>(rotation,0x10),&At<float>(rootRotation,0x10),now);
                Multiply(now, undo, delta);
                if (s.factor != 1)
                {
                    FanMotion::Scaled(s.before, delta, s.factor, s.turned);
                    memcpy(s.before, delta, sizeof(s.before));
                }
                void* args[] = { s.factor != 1 ? s.turned : delta };
                alive = Invoke(m_setLocalRotation, s.ours, args);
            }
            if (!alive)
            {
                g_spinners.erase(g_spinners.begin() + i);   // the part is gone
                continue;
            }
            ++i;
        }
    }

    // One empty object per fan of the model, at its axis. Fans are paired with the base part's rotators
    // in order along the card; spare fans follow the last rotator.
    std::vector<void*> BuildFans(const ModelAssets& model, const std::wstring& partId, void* gameObject, void* root, void* pivotTransform, void* layer)
    {
        std::vector<void*> nodes(model.fans.size(), nullptr);
        if (model.fans.empty())
            return nodes;

        bool includeInactive = true;
        void* found = Do(m_getComponentsInChildren, gameObject, { t_fan, &includeInactive });
        std::vector<std::tuple<float, void*, void*>> rotators;   // offset, rotator, Fan
        for (uintptr_t i = 0; found && i < At<uintptr_t>(found, 0x18); ++i)
        {
            void* component = (&At<void*>(found, 0x20))[i];
            if (component && model.pcbs1Spin) g_fanDiagnostics.Report(component, partId.c_str());
            if (!component) continue;
            void* object = At<void*>(component, f_rotator);
            if (!object)
                continue;
            void* transform = Need(Do(m_getTransform, object), "a rotator transform");
            void* world = Need(Do(m_getPosition, transform), "a rotator position");
            void* local = Need(Do(m_inverseTransformPoint, root, { &At<float>(world, 0x10) }), "a rotator offset");
            rotators.push_back({ At<float>(local, 0x10), transform, component });
        }
        std::sort(rotators.begin(), rotators.end());

        std::vector<size_t> order(model.fans.size());
        for (size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::sort(order.begin(), order.end(),
            [&](size_t a, size_t b) { return model.fans[a].position[0] < model.fans[b].position[0]; });

        for (size_t n = 0; n < order.size(); ++n)
        {
            const FanDef& fan = model.fans[order[n]];
            Transform3 at = { { fan.position[0], fan.position[1], fan.position[2] }, { 0, 0, 0, 1 }, { 1, 1, 1 } };
            void* node = NewChild("ModelFan", pivotTransform, layer, at);
            nodes[order[n]] = Need(Do(m_getTransform, node), "a fan transform");
            if (rotators.empty())
                continue;
            const auto& base = rotators[n < rotators.size() && !model.oneDrive ? n : rotators.size() - 1];
            Spinner spinner = { nodes[order[n]], std::get<1>(base), root, std::get<2>(base), {} };
            spinner.factor = model.fanSpeed;
            if (!RotationInPart(spinner.rotator, root, spinner.start))
                continue;
            Keeping(spinner.ours), Keeping(spinner.rotator), Keeping(spinner.fan), Keeping(root);
            g_spinners.push_back(spinner);
        }
        Trace("[*] %zu fans follow %zu rotators of the base part", model.fans.size(), rotators.size());
        return nodes;
    }

