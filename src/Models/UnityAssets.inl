
    void* Call(void* method, void* self, void** args = nullptr)
    {
        void* result = nullptr;
        return Invoke(method, self, args, &result) ? result : nullptr;
    }

    #include "FanDiagnostics.inl"
    #include "NativeFan.inl"
    #include "FanSurface.inl"

    // Every Unity call that builds the model goes through here, so a failure ends in one place.
    void* Do(void* method, void* self, std::initializer_list<void*> args = {})
    {
        std::vector<void*> list(args);
        void* result = nullptr;
        if (!Invoke(method, self, list.empty() ? nullptr : list.data(), &result))
            throw std::runtime_error(std::string("Unity call failed: ") + il2cpp_method_get_name(method));
        return result;
    }

    void* Need(void* object, const char* what)
    {
        if (!object)
            throw std::runtime_error(std::string("Could not get ") + what);
        return object;
    }

    // Kept for the whole session: never collected, never unloaded between scenes.
    void* Keep(void* asset)
    {
        int dontUnload = 32;    // HideFlags.DontUnloadUnusedAsset
        Do(m_setHideFlags, asset, { &dontUnload });
        return Need(RetainSession(asset),"an asset handle");
    }

    // Array data starts at 0x20: klass, monitor, bounds, length.
    void* NewArray(void* klass, size_t length, const void* data, size_t bytes)
    {
        void* array = Need(il2cpp_array_new(klass, length), "an array");
        memcpy(&At<char>(array, 0x20), data, bytes);
        return array;
    }

    void DiscardObject(void* object)
    {
        if (m_destroyObject)
        {
            void* args[] = { object };
            if (Invoke(m_destroyObject,nullptr,args)) return;
        }
        int flags = 0;
        Do(m_setHideFlags,object,{ &flags });
    }

    void* CreateMesh(const Piece& piece, Undo& undo)
    {
        void* mesh = Need(il2cpp_object_new(c_mesh), "a mesh");
        Do(m_meshCtor, mesh);
        undo.add([mesh] { g_sessionRoots.discard(mesh,il2cpp_gchandle_free); });
        undo.add([mesh] { DiscardObject(mesh); });
        const size_t count = piece.positions.size() / 3;
        if (count > 65535)
        {
            int uint32 = 1;
            Do(m_setIndexFormat, mesh, { &uint32 });
        }
        auto set = [&](void* method, void* klass, const std::vector<float>& values)
        {
            if (!values.empty())
                Do(method, mesh, { NewArray(klass, count, values.data(), values.size() * 4) });
        };
        set(m_setVertices, c_vector3, piece.positions);
        set(m_setUv, c_vector2, piece.uvs);
        Do(m_setTriangles, mesh, { NewArray(c_int32, piece.triangles.size(), piece.triangles.data(), piece.triangles.size() * 4) });
        if (piece.normals.empty())
            Do(m_recalcNormals, mesh);
        else
            set(m_setNormals, c_vector3, piece.normals);
        set(m_setTangents, c_vector4, piece.tangents);
        Do(m_recalcBounds, mesh);
        return Keep(mesh);
    }

    void* CreateTexture(const std::vector<char>& png, bool linear)
    {
        void* texture = Need(il2cpp_object_new(c_texture), "a texture");
        int size = 4, rgba32 = 4;
        bool mips = true;
        Do(m_textureCtor, texture, { &size, &size, &rgba32, &mips, &linear });
        Undo undo;
        undo.add([texture] { DiscardObject(texture); });
        void* loaded = Do(m_loadImage, nullptr, { texture, NewArray(c_byte, png.size(), png.data(), png.size()) });
        if (!loaded || !At<bool>(loaded, 0x10))
            throw std::runtime_error("Unity could not read a PNG");
        Keep(texture);
        undo.commit();
        return texture;
    }

