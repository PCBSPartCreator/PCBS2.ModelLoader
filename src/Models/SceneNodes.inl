    void* NewChild(const char* name, void* parentTransform, void* layer, const Transform3& t)
    {
        void* object = Need(il2cpp_object_new(c_gameObject), "a game object");
        Do(m_newGameObject, object, { il2cpp_string_new(name) });
        Undo undo;
        undo.add([object] { DiscardObject(object); });
        Do(m_setLayer, object, { layer });
        void* transform = Need(Do(m_getTransform, object), "a transform");
        bool worldStays = false;
        Do(m_setParent, transform, { parentTransform, &worldStays });
        Transform3 copy = t;
        Do(m_setLocalPosition, transform, { copy.position });
        Do(m_setLocalRotation, transform, { copy.rotation });
        Do(m_setLocalScale, transform, { copy.scale });
        undo.commit();
        return object;
    }

