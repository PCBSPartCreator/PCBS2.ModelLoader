    // LED geometry follows the on state of the base part's own LED components, so the game decides.
    struct Lamp
    {
        void* renderer;
        const BuiltPiece* piece;
        std::vector<void*> leds;
        bool on;
        std::vector<int> slots;     // only these material slots (the base rotor's blades), else the whole renderer
    };
    std::vector<Lamp> g_lamps;

    SceneRoots g_sceneRoots;
    void* Keeping(void* object)
    {
        return Need(g_sceneRoots.keep(object,[](void* obj){return il2cpp_gchandle_new(obj,false);}),
            "a live scene handle");
    }

    // The game's colour, so the part shows what the lighting app says; PCBS1 only gives the strength.
    // Match dim RAM LEDs to the GPU emission range.
    // The glow block is shared, so it is coloured right before each use.
    // Returns the block to show: a picture keeps its own colours only while the LED is white.
    void* Colour(const BuiltPiece& piece, void* led)
    {
        const float* picked = &At<float>(led, f_ledColour);
        // Clear blades glow less, or the light alone would make them look solid.
        const float strength = (std::max)({ piece.emissive[0], piece.emissive[1], piece.emissive[2], 3.35f }) * (piece.tint[3] < 0.95f ? piece.tint[3] : 1);
        float colour[4] = { picked[0] * strength, picked[1] * strength, picked[2] * strength, piece.emissive[3] };
        static void* name = nullptr;    // made once: this runs every frame
        if (!name)
            name=PropertyKey("_EmissiveColor");
        void* block = piece.plainGlow && !IsWhite(picked) ? piece.plainGlow : piece.glow;
        if(!name)return block;
        void* args[] = { name, colour };
        Invoke(m_blockSetColor, block, args);
        return block;
    }

    void UpdateLamps()
    {
        for (size_t i = 0; i < g_lamps.size();)
        {
            Lamp& lamp = g_lamps[i];
            void* lit = nullptr;
            for (void* led : lamp.leds)
                if (At<bool>(led, f_ledOn))
                    lit = led;
            const bool on = lit != nullptr;
            void* args[] = { on ? Colour(*lamp.piece, lit) : lamp.piece->block };
            bool alive = true;
            for (int slot : lamp.slots)
            {
                void* at[] = { args[0], &slot };
                alive = alive && Invoke(m_setBlockAt, lamp.renderer, at);
            }
            if (lamp.slots.empty() ? !Invoke(m_setBlock, lamp.renderer, args) : !alive)
            {
                g_lamps.erase(g_lamps.begin() + i);     // the part is gone
                continue;
            }
            if (on != lamp.on)
                Trace("[*] LED %s", on ? "on" : "off");
            lamp.on = on;
            ++i;
        }
    }

