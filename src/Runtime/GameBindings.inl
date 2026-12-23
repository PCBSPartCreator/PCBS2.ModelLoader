
    int f_partDesc, f_id, f_lighting, f_allowRecolour, f_allowEffects, f_defaultColour;
    void* c_mesh, * c_vector2, * c_vector3, * c_vector4, * c_int32, * c_byte, * c_gameObject, * c_texture, * c_block;
    void* t_meshFilter, * t_meshRenderer;
    void* m_getComponentsInChildren, * m_getComponent, * m_getSharedMesh, * m_setSharedMesh, * m_getEnabled, * m_setEnabled;
    void *m_destroyObject, *m_getBoxCentre, *m_getBoxSize, *m_getForceOff;
    void* m_getName, * m_setName, * m_setHideFlags, * m_findAll;
    void* m_setMeshBounds, * m_getVertices, * m_setSharedMaterials, * m_meshCtor, * m_setVertices, * m_setNormals, * m_setTangents, * m_setUv, * m_setTriangles, * m_setIndexFormat;
    void* m_recalcNormals, * m_recalcBounds, * m_getBounds;
    void* m_newGameObject, * m_addComponent, * m_getTransform, * m_getGameObject, * m_getLayer, * m_setLayer, * m_setActive;
    void* m_getLocalPosition, *m_psuActiveSelf;
    int f_initialPos;
    void* m_setParent, * m_setLocalPosition, * m_setLocalRotation, * m_setLocalScale, * m_getLocalRotation, * m_getLocalScale;
    void* m_getMaterials, * m_setMaterial, * m_getKeywords, * m_setShadows, * m_getFloat;
    void* c_material, * m_copyMaterial, * m_enableKeyword, * m_setRenderQueue;
    void* m_getPosition, * m_setPosition, * m_transformPoint, * m_inverseTransformPoint;
    void* t_connector, * t_led, * t_fan;
    void* m_getRotation, * m_getShader, * t_material;
    void* m_createSprite, * m_getWidth, * m_getHeight, * m_setSprite;
    int f_shopImage, f_inventoryImage;
    // The "new for PCBS2" mark, copied for PCBS1 parts.
    void* c_shopItem, * t_image, * t_tooltip, * m_getParent, * m_find, * m_clone, * m_setColour, * m_toolTipSet;
    int f_newForTwo, f_waterIcon, f_tooltipKey;
    void* t_itemDisplay, * t_gameObject, * m_load, * m_getSizeDelta, * m_setSizeDelta;
    void* m_setForceRenderingOff;
    int f_ledRenderers;
    void* t_slot;       // null when the game changed; adapters then stay as the base part has them
    int f_slotType, f_autoPart;
    int f_cableEnd, f_cableByHand;
    void* t_boxCollider, * m_setBoxCentre, * m_setBoxSize;
    void* t_componentPC, * m_refreshRenderables;
    int f_fanAxis, f_screwModel, f_cableModel, f_flippedPosition, f_flipState, f_centreOfRotation, f_fanModel, f_rotator, f_blurData, f_blades, f_speed, f_defaultSpeed;
    int f_ledOn, f_ledColour;
    void* m_iconFilter, * m_iconWrap, * m_iconAniso, * m_iconBias;
    void* m_textureCtor, * m_loadImage;
    void* m_blockCtor, * m_blockSetColor, * m_blockSetTexture, * m_blockSetFloat, * m_blockSetVector, * m_setBlock, * m_setBlockAt;

    bool Resolve()
    {
        bool ok = true;
        auto klass = [&ok](const char* ns, const char* name)
        {
            void* found = FindClass(ns, name);
            ok = ok && found;
            return found;
        };
        auto method = [&ok](void* owner, const char* name, const char* result, const char* types, bool isStatic)
        {
            void* found = CheckedMethod(owner, name, result, types, isStatic);
            ok = ok && found;
            return found;
        };

        void* part = klass("", "PartInstance"), * desc = klass("", "PartDesc");
        c_mesh = klass("UnityEngine", "Mesh");
        c_vector2 = klass("UnityEngine", "Vector2");
        c_vector3 = klass("UnityEngine", "Vector3");
        c_vector4 = klass("UnityEngine", "Vector4");
        c_int32 = klass("System", "Int32");
        c_byte = klass("System", "Byte");
        c_gameObject = klass("UnityEngine", "GameObject");
        c_texture = klass("UnityEngine", "Texture2D");
        c_block = klass("UnityEngine", "MaterialPropertyBlock");
        void* component = klass("UnityEngine", "Component"), * transform = klass("UnityEngine", "Transform");
        void* filter = klass("UnityEngine", "MeshFilter"), * renderer = klass("UnityEngine", "Renderer");
        void* meshRenderer = klass("UnityEngine", "MeshRenderer"), * material = klass("UnityEngine", "Material");
        void* object = klass("UnityEngine", "Object"), * images = klass("UnityEngine", "ImageConversion");
        void* resources = klass("UnityEngine", "Resources");
        void* connector = klass("", "PowerConnector"), * led = klass("", "LED"), * fan = klass("", "Fan"), * blur = klass("", "FanBlurData");
        if (!ok)
            return false;

        f_partDesc = CheckedField(part, "m_partDesc", "PartDesc");
        f_id = CheckedField(desc, "m_id", "System.String");
        f_lighting = CheckedField(desc, "m_componentLighting", "System.String");
        t_meshFilter = il2cpp_type_get_object(il2cpp_class_get_type(filter));
        t_meshRenderer = il2cpp_type_get_object(il2cpp_class_get_type(meshRenderer));

        m_getComponentsInChildren = method(c_gameObject, "GetComponentsInChildren", "UnityEngine.Component[]", "System.Type,System.Boolean", false);
        m_getComponent = method(component, "GetComponent", "UnityEngine.Component", "System.Type", false);
        m_getSharedMesh = method(filter, "get_sharedMesh", "UnityEngine.Mesh", "", false);
        m_setSharedMesh = method(filter, "set_sharedMesh", "System.Void", "UnityEngine.Mesh", false);
        m_getEnabled = method(renderer, "get_enabled", "System.Boolean", "", false);
        m_setEnabled = method(renderer, "set_enabled", "System.Void", "System.Boolean", false);
        m_destroyObject = CheckedMethod(object, "Destroy", "System.Void", "UnityEngine.Object", true);
        m_getForceOff = FindMethod(renderer,"get_forceRenderingOff",0,nullptr,true)
            ? CheckedMethod(renderer,"get_forceRenderingOff","System.Boolean","",false) : nullptr;
        m_getName = method(object, "get_name", "System.String", "", false);
        m_setName = method(object, "set_name", "System.Void", "System.String", false);
        m_setHideFlags = method(object, "set_hideFlags", "System.Void", "UnityEngine.HideFlags", false);
        m_findAll = method(resources, "FindObjectsOfTypeAll", "UnityEngine.Object[]", "System.Type", true);
        m_meshCtor = method(c_mesh, ".ctor", "System.Void", "", false);
        m_setVertices = method(c_mesh, "set_vertices", "System.Void", "UnityEngine.Vector3[]", false);
        m_getVertices = method(c_mesh, "get_vertices", "UnityEngine.Vector3[]", "", false);
        m_setMeshBounds = method(c_mesh, "set_bounds", "System.Void", "UnityEngine.Bounds", false);
        m_setNormals = method(c_mesh, "set_normals", "System.Void", "UnityEngine.Vector3[]", false);
        m_setTangents = method(c_mesh, "set_tangents", "System.Void", "UnityEngine.Vector4[]", false);
        m_setUv = method(c_mesh, "set_uv", "System.Void", "UnityEngine.Vector2[]", false);
        m_setTriangles = method(c_mesh, "set_triangles", "System.Void", "System.Int32[]", false);
        m_setIndexFormat = method(c_mesh, "set_indexFormat", "System.Void", "UnityEngine.Rendering.IndexFormat", false);
        m_recalcNormals = method(c_mesh, "RecalculateNormals", "System.Void", "", false);
        m_recalcBounds = method(c_mesh, "RecalculateBounds", "System.Void", "", false);
        m_getBounds = method(c_mesh, "get_bounds", "UnityEngine.Bounds", "", false);
        m_newGameObject = method(c_gameObject, ".ctor", "System.Void", "System.String", false);
        m_addComponent = method(c_gameObject, "AddComponent", "UnityEngine.Component", "System.Type", false);
        m_getTransform = method(c_gameObject, "get_transform", "UnityEngine.Transform", "", false);
        m_getLayer = method(c_gameObject, "get_layer", "System.Int32", "", false);
        m_setLayer = method(c_gameObject, "set_layer", "System.Void", "System.Int32", false);
        m_psuActiveSelf = CheckedMethod(c_gameObject, "get_activeSelf", "System.Boolean", "", false);
        m_setActive = method(c_gameObject, "SetActive", "System.Void", "System.Boolean", false);
        m_getGameObject = method(component, "get_gameObject", "UnityEngine.GameObject", "", false);
        m_setParent = method(transform, "SetParent", "System.Void", "UnityEngine.Transform,System.Boolean", false);
        m_setLocalPosition = method(transform, "set_localPosition", "System.Void", "UnityEngine.Vector3", false);
        m_getLocalPosition = method(transform, "get_localPosition", "UnityEngine.Vector3", "", false);
        m_getLocalScale = method(transform, "get_localScale", "UnityEngine.Vector3", "", false);
        m_setLocalRotation = method(transform, "set_localRotation", "System.Void", "UnityEngine.Quaternion", false);
        m_getLocalRotation = method(transform, "get_localRotation", "UnityEngine.Quaternion", "", false);
        m_setLocalScale = method(transform, "set_localScale", "System.Void", "UnityEngine.Vector3", false);
        m_getPosition = method(transform, "get_position", "UnityEngine.Vector3", "", false);
        m_setPosition = method(transform, "set_position", "System.Void", "UnityEngine.Vector3", false);
        m_transformPoint = method(transform, "TransformPoint", "UnityEngine.Vector3", "UnityEngine.Vector3", false);
        m_inverseTransformPoint = method(transform, "InverseTransformPoint", "UnityEngine.Vector3", "UnityEngine.Vector3", false);
        t_connector = il2cpp_type_get_object(il2cpp_class_get_type(connector));
        t_led = il2cpp_type_get_object(il2cpp_class_get_type(led));
        t_fan = il2cpp_type_get_object(il2cpp_class_get_type(fan));
        f_rotator = CheckedField(fan, "rotator", "UnityEngine.GameObject");
        f_blurData = CheckedField(fan, "BlurData", "FanBlurData");
        f_speed = CheckedField(fan, "speed", "System.Single");
        f_defaultSpeed = CheckedField(fan, "defaultSpeed", "System.Single");
        f_initialPos = CheckedField(fan, "initialPos", "UnityEngine.Vector3");
        f_fanModel = CheckedField(fan, "fanModel", "UnityEngine.GameObject");
        f_blades = CheckedField(blur, "Blades", "System.Collections.Generic.List<FanBlade>");
        f_centreOfRotation = CheckedField(fan, "m_centreOfRotation", "UnityEngine.Transform");
        f_flippedPosition = CheckedField(fan, "fanFlippedPosition", "UnityEngine.Vector3");
        f_flipState = CheckedField(fan, "currentFlipState", "System.Boolean");
        f_screwModel = CheckedField(fan, "screwModel", "UnityEngine.GameObject");
        f_cableModel = CheckedField(fan, "cableModel", "UnityEngine.GameObject");
        f_fanAxis = CheckedField(fan, "axis", "System.Int32");
        m_getRotation = method(transform, "get_rotation", "UnityEngine.Quaternion", "", false);
        m_getShader = method(material, "get_shader", "UnityEngine.Shader", "", false);
        void* sprite = klass("UnityEngine", "Sprite"), * texture = klass("UnityEngine", "Texture");
        if (!ok)
            return false;
        m_createSprite = method(sprite, "Create", "UnityEngine.Sprite", "UnityEngine.Texture2D,UnityEngine.Rect,UnityEngine.Vector2", true);
        m_getWidth = method(texture, "get_width", "System.Int32", "", false);
        m_getHeight = method(texture, "get_height", "System.Int32", "", false);
        void* image = klass("UnityEngine.UI", "Image"), * shopItem = klass("", "BaseShopItem"), * itemDisplay = klass("", "ItemDisplay");
        if (!ok)
            return false;
        m_setSprite = method(image, "set_sprite", "System.Void", "UnityEngine.Sprite", false);
        f_shopImage = CheckedField(shopItem, "m_productImage", "UnityEngine.UI.Image");
        f_inventoryImage = CheckedField(itemDisplay, "componentImage", "UnityEngine.UI.Image");
        if (f_shopImage < 0 || f_inventoryImage < 0)
            return false;
        c_shopItem = klass("", "ShopItem");
        void* tooltip = klass("", "MouseOverToolTip"), * toolTips = FindClass("", "ToolTips"), * graphic = klass("UnityEngine.UI", "Graphic");
        if (!ok)
            return false;
        t_image = il2cpp_type_get_object(il2cpp_class_get_type(image));
        t_tooltip = il2cpp_type_get_object(il2cpp_class_get_type(tooltip));
        m_getParent = method(transform, "get_parent", "UnityEngine.Transform", "", false);
        t_itemDisplay = il2cpp_type_get_object(il2cpp_class_get_type(itemDisplay));
        t_gameObject = il2cpp_type_get_object(il2cpp_class_get_type(c_gameObject));
        void* rectTransform = klass("UnityEngine", "RectTransform");
        if (!ok)
            return false;
        m_load = method(resources, "Load", "UnityEngine.Object", "System.String,System.Type", true);
        m_getSizeDelta = method(rectTransform, "get_sizeDelta", "UnityEngine.Vector2", "", false);
        m_setSizeDelta = method(rectTransform, "set_sizeDelta", "System.Void", "UnityEngine.Vector2", false);
        m_find = method(transform, "Find", "UnityEngine.Transform", "System.String", false);
        m_clone = method(object, "Instantiate", "UnityEngine.Object", "UnityEngine.Object,UnityEngine.Transform", true);
        m_setColour = method(graphic, "set_color", "System.Void", "UnityEngine.Color", false);
        m_toolTipSet = CheckedMethod(toolTips, "Set", "System.Void", "System.String,UnityEngine.MonoBehaviour,System.String,System.String,System.Nullable<UnityEngine.Vector3>", true);
        f_newForTwo = CheckedField(itemDisplay, "NewForTwoIcon", "UnityEngine.GameObject");
        f_waterIcon = CheckedField(c_shopItem, "waterIcon", "UnityEngine.GameObject");
        f_tooltipKey = CheckedField(tooltip, "LocalizationLocation", "System.String");
        if (f_newForTwo < 0 || f_waterIcon < 0 || f_tooltipKey < 0)
            return false;
        t_material = il2cpp_type_get_object(il2cpp_class_get_type(material));
        f_ledOn = CheckedField(led, "m_isOn", "System.Boolean");
        f_ledColour = CheckedField(led, "m_lightColor", "UnityEngine.Color");
        f_defaultColour = CheckedField(led, "m_defaultColor", "UnityEngine.Color");
        f_allowRecolour = CheckedField(led, "m_allowRecolour", "System.Boolean");
        f_allowEffects = CheckedField(led, "m_allowEffects", "System.Boolean");
        f_ledRenderers = CheckedField(led, "m_renderers", "System.Collections.Generic.List<UnityEngine.Renderer>");
        m_setForceRenderingOff = method(renderer, "set_forceRenderingOff", "System.Void", "System.Boolean", false);
        if (void* box = FindClass("UnityEngine", "BoxCollider"))
        {
            t_boxCollider = il2cpp_type_get_object(il2cpp_class_get_type(box));
            m_setBoxCentre = CheckedMethod(box, "set_center", "System.Void", "UnityEngine.Vector3", false);
            m_setBoxSize = CheckedMethod(box, "set_size", "System.Void", "UnityEngine.Vector3", false);
            m_getBoxCentre = CheckedMethod(box, "get_center", "UnityEngine.Vector3", "", false);
            m_getBoxSize = CheckedMethod(box, "get_size", "UnityEngine.Vector3", "", false);
            if (!m_setBoxCentre || !m_setBoxSize || !m_getBoxCentre || !m_getBoxSize)
                t_boxCollider = nullptr;
        }
        if (!t_boxCollider)
            Log("[-] No collision box access");
        if (void* slot = FindClass("", "Slot"))
        {
            f_slotType = CheckedField(slot, "m_slotType", "Slot.SlotType");
            f_autoPart = CheckedField(slot, "m_autoInstantiatePartID", "System.String");
            if (f_slotType >= 0 && f_autoPart >= 0)
                t_slot = il2cpp_type_get_object(il2cpp_class_get_type(slot));
        }
        if (void* part = FindClass("", "ComponentPC"))
        {
            t_componentPC = il2cpp_type_get_object(il2cpp_class_get_type(part));
            m_refreshRenderables = CheckedMethod(part, "RefreshRenderables", "System.Void", "", false);
        }
        if (!m_refreshRenderables)
            Log("[-] No outline access, the selection outline keeps the base shape");
        m_getMaterials = method(renderer, "get_sharedMaterials", "UnityEngine.Material[]", "", false);
        m_setSharedMaterials = method(renderer, "set_sharedMaterials", "System.Void", "UnityEngine.Material[]", false);
        c_material = material;
        m_copyMaterial = method(material, ".ctor", "System.Void", "UnityEngine.Material", false);
        m_enableKeyword = method(material, "EnableKeyword", "System.Void", "System.String", false);
        m_setRenderQueue = method(material, "set_renderQueue", "System.Void", "System.Int32", false);
        m_setMaterial = method(renderer, "set_sharedMaterial", "System.Void", "UnityEngine.Material", false);
        m_getFloat = CheckedMethod(material, "GetFloat", "System.Single", "System.String", false);
        m_setShadows = CheckedMethod(renderer, "set_shadowCastingMode", "System.Void", "UnityEngine.Rendering.ShadowCastingMode", false);
        m_getKeywords = method(material, "get_shaderKeywords", "System.String[]", "", false);
        m_iconFilter = CheckedMethod(texture, "set_filterMode", "System.Void", "UnityEngine.FilterMode", false);
        m_iconWrap = CheckedMethod(texture, "set_wrapMode", "System.Void", "UnityEngine.TextureWrapMode", false);
        m_iconAniso = CheckedMethod(texture, "set_anisoLevel", "System.Void", "System.Int32", false);
        m_iconBias = CheckedMethod(texture, "set_mipMapBias", "System.Void", "System.Single", false);
        m_textureCtor = method(c_texture, ".ctor", "System.Void", "System.Int32,System.Int32,UnityEngine.TextureFormat,System.Boolean,System.Boolean", false);
        m_loadImage = method(images, "LoadImage", "System.Boolean", "UnityEngine.Texture2D,System.Byte[]", true);
        m_blockCtor = method(c_block, ".ctor", "System.Void", "", false);
        m_blockSetColor = method(c_block, "SetColor", "System.Void", "System.String,UnityEngine.Color", false);
        m_blockSetTexture = method(c_block, "SetTexture", "System.Void", "System.String,UnityEngine.Texture", false);
        m_blockSetFloat = method(c_block, "SetFloat", "System.Void", "System.String,System.Single", false);
        m_blockSetVector = method(c_block, "SetVector", "System.Void", "System.String,UnityEngine.Vector4", false);
        m_setBlock = method(renderer, "SetPropertyBlock", "System.Void", "UnityEngine.MaterialPropertyBlock", false);
        m_setBlockAt = method(renderer, "SetPropertyBlock", "System.Void", "UnityEngine.MaterialPropertyBlock,System.Int32", false);
        return ok && f_partDesc >= 0 && f_id >= 0 && f_ledOn >= 0 && f_ledColour >= 0 && f_rotator >= 0 && f_ledRenderers >= 0
            && f_lighting >= 0 && f_defaultColour >= 0 && f_allowRecolour >= 0 && f_allowEffects >= 0;
    }

