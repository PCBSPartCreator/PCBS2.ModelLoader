    // The shop would show the base part; this is the PCBS1 picture of the part, if the model folder has one.
    void* Icon(ModelAssets& model)
    {
        if (model.icon || model.noIcon)
            return model.icon;
        model.noIcon = true;    // stays set if there is no picture or loading throws
        try
        {
            void* texture = CreateTexture(ReadFileBytes(TextureDir(model.dir) + "icon.png"), false);
            int bilinear = 1, clamp = 1, aniso = 1;
            float bias = 0.0f;
            try
            {
                if (m_iconFilter) Do(m_iconFilter, texture, { &bilinear });
                if (m_iconWrap) Do(m_iconWrap, texture, { &clamp });
                if (m_iconAniso) Do(m_iconAniso, texture, { &aniso });
                if (m_iconBias) Do(m_iconBias, texture, { &bias });
            }
            catch (const std::exception& e) { Log("[Icon] Texture settings unavailable: %s", e.what()); }
            float rect[4] = { 0, 0, static_cast<float>(At<int>(Need(Do(m_getWidth, texture), "the width"), 0x10)),
                static_cast<float>(At<int>(Need(Do(m_getHeight, texture), "the height"), 0x10)) };
            float pivot[2] = { 0.5f, 0.5f };
            model.icon = Keep(Need(Do(m_createSprite, nullptr, { texture, rect, pivot }), "a sprite"));
            model.noIcon = false;
        }
        catch (const std::exception& e)
        {
            Log("[Icon] No icon: %s", e.what());
        }
        return model.icon;
    }

    typedef void* (*ProductIconFn)(void* self, void* desc, void* miscData, bool mini, void* method);
    ProductIconFn o_productIcon;

    void* SafeIcon(void* desc)
    {
        __try
        {
            const PartEntry* model = desc ? ModelFor(desc) : nullptr;
            return model ? Icon(*model->assets) : nullptr;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
    }

    void* ProductIconHook(void* self, void* desc, void* miscData, bool mini, void* method)
    {
        if (!g_active) return o_productIcon(self, desc, miscData, mini, method);
        void* own = SafeIcon(desc);
        return own ? own : o_productIcon(self, desc, miscData, mini, method);
    }

    // Shop and inventory do not ask GetProductIcon; they fill their own image, so it is replaced afterwards.
    typedef void (*LoadImageFn)(void* self, void* desc, void* miscData, void* item, void* method);
    LoadImageFn o_shopImage, o_inventoryImage;

    void ShowIcon(void* self, int imageField, void* desc)
    {
        void* sprite = SafeIcon(desc);
        void* image = sprite ? At<void*>(self, imageField) : nullptr;
        void* args[] = { sprite };
        if (image)
            Invoke(m_setSprite, image, args);
    }

