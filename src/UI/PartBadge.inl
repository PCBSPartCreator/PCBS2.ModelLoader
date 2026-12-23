
    // PCBS2's own "new for PCBS2" mark in orange. It is taken from the game at run time, so no picture ships with the addon.
    void* PrefabMark()
    {
        void* prefab = Need(Do(m_load, nullptr, { il2cpp_string_new("programs/components/ItemDisplay"), t_gameObject }), "the inventory entry");
        bool inactive = true;
        void* displays = Need(Do(m_getComponentsInChildren, prefab, { t_itemDisplay, &inactive }), "its display");
        if (!At<uintptr_t>(displays, 0x18))
            throw std::runtime_error("the inventory entry has no display");
        return Need(At<void*>((&At<void*>(displays, 0x20))[0], f_newForTwo), "the PCBS2 mark");
    }

    void Size(void* gameObject, float* size)
    {
        void* boxed = Need(Do(m_getSizeDelta, Need(Do(m_getTransform, gameObject), "a transform")), "a size");
        memcpy(size, &At<float>(boxed, 0x10), 2 * sizeof(float));
    }

    // The game collects strings nobody holds on to, so the key is made once and pinned.
    void* BadgeKey()
    {
        static void* key = nullptr;
        if (!key)
        {
            key=Need(RetainSession(il2cpp_string_new("PCBS1_BADGE"),true),"a badge key");
        }
        return key;
    }

    // Shop tiles and inventory entries are reused, so the mark is switched on or off every time one is filled.
    // anchor is the icon the mark is put beside; in the shop it also gives the size.
    void SetBadge(void* anchor, bool shop, bool ours)
    {
        try
        {
            if (!anchor)
                return;
            void* parent = Need(Do(m_getParent, Need(Do(m_getTransform, anchor), "the icon transform")), "the icon parent");
            void* found = Do(m_find, parent, { il2cpp_string_new("PCBS1Badge") });
            void* badge = found ? Do(m_getGameObject, found) : nullptr;
            if (!badge)
            {
                if (!ours)
                    return;
                void* source = shop ? PrefabMark() : anchor;
                badge = Need(Do(m_clone, nullptr, { source, parent }), "a copy of the icon");
                Do(m_setName, badge, { il2cpp_string_new("PCBS1Badge") });
                float scale = 1;
                if (shop)
                {
                    float wanted[2], own[2];
                    Size(anchor, wanted);
                    Size(source, own);
                    if (wanted[0] > 0 && own[0] > 0)
                        scale = wanted[0] / own[0];
                    Do(m_setSizeDelta, Do(m_getTransform, badge), { wanted });
                }
                bool inactive = true;
                void* images = Do(m_getComponentsInChildren, badge, { t_image, &inactive });
                float orange[4] = { 0.93f, 0.45f, 0.04f, 1 };
                float size[3] = { scale, scale, 1 };
                // The first image is the white disc; the ones above it carry the colour.
                for (uintptr_t i = 1; images && i < At<uintptr_t>(images, 0x18); ++i)
                {
                    void* image = (&At<void*>(images, 0x20))[i];
                    Do(m_setColour, image, { orange });
                    Do(m_setLocalScale, Do(m_getTransform, Do(m_getGameObject, image)), { size });
                }
                void* tips = Do(m_getComponentsInChildren, badge, { t_tooltip, &inactive });
                if (tips && At<uintptr_t>(tips, 0x18))
                    At<void*>((&At<void*>(tips, 0x20))[0], f_tooltipKey) = BadgeKey();
                else
                    Trace("[*] The PCBS1 mark has no tooltip");
            }
            Do(m_setActive, badge, { &ours });
        }
        catch (const std::exception& e) { Log("[-] No PCBS1 mark: %s", e.what()); }
    }

    void ShowBadge(void* self, void* desc, int iconField, bool shop)
    {
        __try
        {
            if (!shop || il2cpp_object_get_class(self) == c_shopItem)
                {
                const PartEntry* model = desc ? ModelFor(desc) : nullptr;
                SetBadge(At<void*>(self, iconField), shop, model && model->partId.rfind(L"PCBS1_", 0) == 0 && model->assets->pcbs1Mark);
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { Log("[-] Badge failed"); }
    }

    typedef void (*PointerFn)(void* self, void* eventData, void* method);
    PointerFn o_tooltipEnter;

    // The game looks its tooltip texts up by key; ours is not in its tables, so it is set directly.
    void TooltipHook(void* self, void* eventData, void* method)
    {
        if (!g_active) return o_tooltipEnter(self, eventData, method);
        __try
        {
            const void* key = At<void*>(self, f_tooltipKey);
            if (key && At<int>(const_cast<void*>(key), 0x10) == 11 && !wcsncmp(&At<wchar_t>(const_cast<void*>(key), 0x14), L"PCBS1_BADGE", 11))
            {
                unsigned char noTarget[24] = {};    // an empty Nullable<Vector3>
                auto set = *static_cast<void (**)(void*, void*, void*, void*, void*, void*)>(m_toolTipSet);
                set(il2cpp_string_new("This part is from PCBS1"), self, nullptr, nullptr, noTarget, m_toolTipSet);
                return;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { }
        o_tooltipEnter(self, eventData, method);
    }

    void ShopImageHook(void* self, void* desc, void* miscData, void* item, void* method)
    {
        o_shopImage(self, desc, miscData, item, method);
        if (!g_active) return;
        ShowIcon(self, f_shopImage, desc);
        ShowBadge(self, desc, f_waterIcon, true);
    }

    void InventoryImageHook(void* self, void* desc, void* miscData, void* item, void* method)
    {
        o_inventoryImage(self, desc, miscData, item, method);
        if (!g_active) return;
        ShowIcon(self, f_inventoryImage, desc);
        ShowBadge(self, desc, f_newForTwo, false);
    }

