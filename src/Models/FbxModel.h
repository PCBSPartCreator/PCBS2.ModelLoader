// Reads renderers, materials and fans straight from an FBX. Included by model.h once its types exist.
// Expected as Blender shows it: metres, Z up, x along the card away from the bracket. The origin is the base part's.
// Empties: "Socket_16pin", "Socket_8pin", "Socket_HDMI" ... place the sockets, "Cable_1", "Cable_2" ... lead the
// cable away from the power socket. Their z arrow points where the cable goes. "Guide_..." objects are left out.
#pragma once
#include "../ufbx/ufbx.h"
#include <memory>
#include <tuple>

// A 1x1 PNG, for materials that are one value instead of a picture.
inline std::vector<char> SolidPng(const unsigned char* rgba)
{
    std::vector<char> out = { char(0x89), 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
    auto number = [&](uint32_t v) { for (int s = 24; s >= 0; s -= 8) out.push_back(char(v >> s)); };
    auto chunk = [&](const char* type, const std::vector<unsigned char>& data)
    {
        number(uint32_t(data.size()));
        const size_t from = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), data.begin(), data.end());
        uint32_t crc = ~0u;
        for (size_t i = from; i < out.size(); ++i)
        {
            crc ^= static_cast<unsigned char>(out[i]);
            for (int bit = 0; bit < 8; ++bit) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
        }
        number(~crc);
    };
    chunk("IHDR", { 0, 0, 0, 1, 0, 0, 0, 1, 8, 6, 0, 0, 0 });
    // zlib with one stored block: filter byte 0 and the pixel, then Adler-32.
    std::vector<unsigned char> z = { 0x78, 1, 1, 5, 0, 0xfa, 0xff, 0, rgba[0], rgba[1], rgba[2], rgba[3] };
    uint32_t a = 1, b = 0;
    for (size_t i = 7; i < 12; ++i) { a += z[i]; b += a; }
    for (uint32_t v : { b >> 8, b, a >> 8, a }) z.push_back(static_cast<unsigned char>(v));
    chunk("IDAT", z);
    chunk("IEND", {});
    return out;
}

// "*rrggbbaa" stands for a plain texture; '*' cannot occur in a file name.
inline std::string SolidName(float r, float g, float b, float a)
{
    char name[16];
    auto byte = [](float v) { return unsigned(v > 0 ? v < 1 ? v * 255 : 255 : 0); };
    snprintf(name, sizeof(name), "*%02x%02x%02x%02x", byte(r), byte(g), byte(b), byte(a));
    return name;
}

inline std::vector<char> SolidPng(const std::string& name)
{
    const unsigned long v = strtoul(name.c_str() + 1, nullptr, 16);
    const unsigned char rgba[4] = { (unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v };
    return SolidPng(rgba);
}

// Which way a picture's x runs on the surface; w tells whether its y is mirrored. A relief picture needs both.
inline void AddTangents(Piece& piece)
{
    const size_t count = piece.positions.size() / 3;
    std::vector<double> along(count * 3), up(count * 3);
    for (size_t t = 0; t + 2 < piece.triangles.size(); t += 3)
    {
        const size_t v[3] = { size_t(piece.triangles[t]), size_t(piece.triangles[t + 1]), size_t(piece.triangles[t + 2]) };
        const float* p[3] = { &piece.positions[v[0] * 3], &piece.positions[v[1] * 3], &piece.positions[v[2] * 3] };
        const float* w[3] = { &piece.uvs[v[0] * 2], &piece.uvs[v[1] * 2], &piece.uvs[v[2] * 2] };
        const double u1 = w[1][0] - w[0][0], u2 = w[2][0] - w[0][0], v1 = w[1][1] - w[0][1], v2 = w[2][1] - w[0][1];
        const double turn = u1 * v2 - u2 * v1 < 0 ? -1 : 1;     // without dividing, large triangles count more
        for (int k = 0; k < 3; ++k)
        {
            const double a = p[1][k] - p[0][k], b = p[2][k] - p[0][k];
            for (const size_t i : v)
            {
                along[i * 3 + k] += turn * (a * v2 - b * v1);
                up[i * 3 + k] += turn * (b * u1 - a * u2);
            }
        }
    }
    piece.tangents.resize(count * 4);
    for (size_t i = 0; i < count; ++i)
    {
        const float* n = &piece.normals[i * 3];
        double t[3] = { along[i * 3], along[i * 3 + 1], along[i * 3 + 2] };
        const double off = t[0] * n[0] + t[1] * n[1] + t[2] * n[2];
        for (int k = 0; k < 3; ++k) t[k] -= off * n[k];
        double length = std::sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
        if (!(length > 1e-12))      // no usable picture coordinates here: any direction on the surface
        {
            const int axis = std::fabs(n[0]) < .7f ? 0 : 1;
            for (int k = 0; k < 3; ++k) t[k] = (k == axis) - n[axis] * n[k];
            length = std::sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
            if (!(length > 0)) length = 1;
        }
        for (double& x : t) x /= length;
        const double* b = &up[i * 3];
        const double side = (n[1] * t[2] - n[2] * t[1]) * b[0] + (n[2] * t[0] - n[0] * t[2]) * b[1] + (n[0] * t[1] - n[1] * t[0]) * b[2];
        for (int k = 0; k < 3; ++k) piece.tangents[i * 4 + k] = float(t[k]);
        piece.tangents[i * 4 + 3] = side < 0 ? -1.0f : 1.0f;
    }
}

// Objects named "Fan_..." spin around their origin, materials named "LED_..." light up.
// shortcut: metal is one number per material, read pbr.metalness.texture when a model needs it
inline void ReadFbx(const std::vector<char>& data, Model& model, bool ledColour = true)
{
    const double unitsPerMetre = 5;
    ufbx_load_opts opts = {};
    opts.file_format = UFBX_FILE_FORMAT_FBX;
    opts.target_axes = ufbx_axes_right_handed_z_up;
    opts.target_unit_meters = 1;
    opts.generate_missing_normals = true;
    opts.ignore_animation = true;
    ufbx_error error;
    const std::unique_ptr<ufbx_scene, void (*)(ufbx_scene*)> scene(ufbx_load_memory(data.data(), data.size(), &opts, &error), ufbx_free_scene);
    if (!scene)
    {
        char text[256];
        ufbx_format_error(text, sizeof(text), &error);
        throw std::runtime_error(std::string("fbx: ") + text);
    }

    auto starts = [](const ufbx_string& name, const char* with) { return !strncmp(name.data, with, strlen(with)); };
    auto glow = [](const ufbx_material* m)
    {
        const ufbx_vec3 c = m->fbx.emission_color.value_vec3;
        const ufbx_real most = c.x > c.y ? c.x > c.z ? c.x : c.z : c.y > c.z ? c.y : c.z;
        return float(most * (m->fbx.emission_factor.has_value ? m->fbx.emission_factor.value_real : 1));
    };
    float brightest = 0;
    for (const ufbx_material* m : scene->materials)
        if (starts(m->name, "LED_") && glow(m) > brightest)
        {
            brightest = glow(m);
            if (!ledColour) continue;
            const ufbx_vec3 c = m->fbx.emission_color.value_vec3;
            const ufbx_real most = c.x > c.y ? c.x > c.z ? c.x : c.z : c.y > c.z ? c.y : c.z;
            for (int i = 0; i < 3; ++i) model.ledColour[i] = float(c.v[i] / most);
            model.hasLedColour = model.ownColour = true;    // starts in it, the player can change it
        }

    std::map<const ufbx_texture*, std::string> pictures;
    auto picture = [&](const ufbx_texture* t) -> std::string
    {
        if (!t) return "";
        const auto known = pictures.find(t);
        if (known != pictures.end()) return known->second;
        const ufbx_blob content = t->content.size ? t->content : t->video ? t->video->content : ufbx_blob{};
        std::string name;
        if (content.size)
        {
            const unsigned char* c = static_cast<const unsigned char*>(content.data);
            const bool png = content.size > 8 && !memcmp(c, "\x89PNG", 4), jpg = content.size > 8 && c[0] == 0xff && c[1] == 0xd8;
            if (png || jpg)
            {
                name = "@" + std::to_string(model.images.size());
                model.images[name].assign(reinterpret_cast<const char*>(c), reinterpret_cast<const char*>(c) + content.size);
            }
            else model.notes.push_back(std::string("picture ") + t->name.data + " is neither PNG nor JPG");
        }
        else
        {
            name = t->filename.data;
            name.erase(0, name.find_last_of("\\/:") + 1);     // npos + 1 is 0
        }
        return pictures[t] = name;
    };

    // Blender keeps "Metallic" in the reflection factor; elsewhere that factor says nothing about metal.
    const bool blender = scene->metadata.exporter == UFBX_EXPORTER_BLENDER_BINARY || scene->metadata.exporter == UFBX_EXPORTER_BLENDER_ASCII;
    auto material = [&](const ufbx_material* m)
    {
        MaterialDef def = {};
        def.fromFbx = true;
        def.metallic = def.smoothness = -1;
        def.normalScale = 1;
        def.emissiveColor[3] = def.tint[3] = 1;
        if (!m)
        {
            def.tint[0] = def.tint[1] = def.tint[2] = .5f;
            def.mask = SolidName(0, 1, 1, .5f);
            return def;
        }
        def.mask = SolidName(float((blender ? m->fbx.reflection_factor : m->pbr.metalness).value_real), 1, 1, float(1 - m->pbr.roughness.value_real));
        const bool led = starts(m->name, "LED_");
        if (!led)
        {
            def.baseColor = picture(m->pbr.base_color.texture);
            def.normal = picture(m->fbx.normal_map.texture);
            def.roughness = picture(m->pbr.roughness.texture);
        }
        for (int i = 0; i < 3; ++i)
        {
            // The game picks an LED's colour, the FBX only says how bright it is next to the others.
            def.tint[i] = led ? .14f : !def.baseColor.empty() ? 1 : float(m->pbr.base_color.value_vec4.v[i]);
            def.emissiveColor[i] = led ? 3.35f : 0;
        }
        // shortcut: one alpha per material, read the opacity picture when a model needs it
        const float alpha = float(ufbx_find_real(&m->props, "Opacity", 1));     // ufbx's own opacity stays 0 for Blender's files
        if (!led && alpha < .95f)
        {
            def.clear = true;
            def.tint[3] = alpha > 0 ? alpha : 0;
            // The game's see-through material may lack a mask map, then it reads these.
            def.metallic = float((blender ? m->fbx.reflection_factor : m->pbr.metalness).value_real);
            def.smoothness = float(1 - m->pbr.roughness.value_real);
        }
        if (led) def.emissive = picture(m->fbx.emission_color.texture);
        if (led && def.emissive.empty() && brightest > 0 && glow(m) < .99f * brightest)
        {
            const float linear = glow(m) / brightest;
            const float grey = linear <= .0031308f ? linear * 12.92f : 1.055f * powf(linear, 1 / 2.4f) - .055f;
            def.emissive = SolidName(grey, grey, grey, 1);
        }
        return def;
    };

    std::map<int, CableStop> stops;     // counted from the socket
    // Everything of one material that moves together becomes one mesh: each mesh costs the game a draw call.
    std::map<std::tuple<int, const ufbx_material*, bool>, std::pair<size_t, size_t>> merged;    // renderer, piece
    for (const ufbx_node* node : scene->nodes)
    {
        if (starts(node->name, "Guide_")) continue;
        const bool cable = starts(node->name, "Cable_"), socket = starts(node->name, "Socket_");
        if (!node->mesh && (cable || socket))
        {
            const ufbx_transform at = ufbx_matrix_to_transform(&node->node_to_world);
            const float position[3] = { float(at.translation.x * unitsPerMetre), float(at.translation.y * unitsPerMetre), float(-at.translation.z * unitsPerMetre) };
            const float rotation[4] = { float(-at.rotation.x), float(-at.rotation.y), float(at.rotation.z), float(at.rotation.w) };
            if (cable)
            {
                CableStop& stop = stops[atoi(node->name.data + strlen("Cable_"))];
                memcpy(stop.position, position, sizeof(position));
                memcpy(stop.rotation, rotation, sizeof(rotation));
                continue;
            }
            ConnectorDef c;
            c.name = node->name.data + strlen("Socket_");
            c.marker = c.name.find("pin") != std::string::npos;     // displays keep the direction they have
            memcpy(c.position, position, sizeof(position));
            memcpy(c.rotation, rotation, sizeof(rotation));
            model.connectors.push_back(c);
            continue;
        }
        const ufbx_mesh* mesh = node->mesh;
        if (!mesh || !mesh->num_triangles) continue;
        if (mesh->num_triangles > 2000000) throw std::runtime_error("fbx: mesh too large");
        RendererDef def = {};
        def.source = node->name.data;
        def.fan = -1;
        def.transform = { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } };
        if (starts(node->name, "Fan_"))
        {
            FanDef fan;
            fan.name = def.source;
            const ufbx_vec3 at = node->node_to_world.cols[3];
            fan.position[0] = float(at.x * unitsPerMetre);
            fan.position[1] = float(at.y * unitsPerMetre);
            fan.position[2] = float(-at.z * unitsPerMetre);
            def.fan = static_cast<int>(model.fans.size());
            model.fans.push_back(fan);
        }

        const ufbx_matrix normals = ufbx_matrix_for_normals(&node->geometry_to_world);
        const bool mirrored = ufbx_matrix_determinant(&node->geometry_to_world) < 0;
        std::vector<uint32_t> corners(mesh->max_face_triangles * 3);
        for (const ufbx_mesh_part& part : mesh->material_parts)
        {
            if (!part.num_triangles) continue;
            const ufbx_material* const source = part.index < node->materials.count ? node->materials[part.index] : nullptr;
            MaterialDef surface = material(source);
            const bool relief = !surface.normal.empty() && mesh->vertex_uv.exists;
            struct Vertex { float position[3], normal[3], uv[2], side; };    // side keeps mirrored halves of a picture apart
            std::vector<Vertex> vertices;
            vertices.reserve(part.num_triangles * 3);
            for (const uint32_t face : part.face_indices)
            {
                const uint32_t triangles = ufbx_triangulate_face(corners.data(), corners.size(), mesh, mesh->faces[face]);
                for (uint32_t t = 0; t < triangles; ++t)
                {
                    for (int c = 0; c < 3; ++c)
                    {
                        // The game's z points the other way, which turns the triangles over; a mirrored object is over already.
                        const uint32_t corner = corners[t * 3 + (mirrored ? c : 2 - c)];
                        const ufbx_vec3 p = ufbx_transform_position(&node->geometry_to_world, mesh->vertex_position[corner]);
                        const ufbx_vec3 n = ufbx_vec3_normalize(ufbx_transform_direction(&normals, mesh->vertex_normal[corner]));
                        Vertex v = { { float(p.x * unitsPerMetre), float(p.y * unitsPerMetre), float(-p.z * unitsPerMetre) },
                            { float(n.x), float(n.y), float(-n.z) } };
                        if (mesh->vertex_uv.exists)
                        {
                            const ufbx_vec2 uv = mesh->vertex_uv[corner];
                            v.uv[0] = float(uv.x);
                            v.uv[1] = float(uv.y);
                        }
                        for (const float* f = v.position; f < v.position + sizeof(v) / sizeof(float); ++f)
                            if (!std::isfinite(*f)) throw std::runtime_error("fbx: non-finite vertex data");
                        vertices.push_back(v);
                    }
                    if (!relief) continue;
                    Vertex* v = vertices.data() + vertices.size() - 3;
                    const float area = (v[1].uv[0] - v[0].uv[0]) * (v[2].uv[1] - v[0].uv[1]) - (v[2].uv[0] - v[0].uv[0]) * (v[1].uv[1] - v[0].uv[1]);
                    v[0].side = v[1].side = v[2].side = area < 0 ? -1.0f : 1.0f;
                }
            }
            std::vector<uint32_t> indices(vertices.size());
            const ufbx_vertex_stream stream = { vertices.data(), vertices.size(), sizeof(Vertex) };
            const size_t count = ufbx_generate_indices(&stream, 1, indices.data(), indices.size(), nullptr, &error);
            if (error.type != UFBX_ERROR_NONE) throw std::runtime_error("fbx: cannot index a mesh");
            Piece piece;
            for (size_t i = 0; i < count; ++i)
            {
                const Vertex& v = vertices[i];
                piece.positions.insert(piece.positions.end(), v.position, v.position + 3);
                piece.normals.insert(piece.normals.end(), v.normal, v.normal + 3);
                piece.uvs.insert(piece.uvs.end(), v.uv, v.uv + 2);
            }
            piece.triangles.assign(indices.begin(), indices.end());
            if (relief) AddTangents(piece);
            const auto place = merged.emplace(std::make_tuple(def.fan, source, relief), std::make_pair(model.renderers.size(), def.pieces.size()));
            if (!place.second)
            {
                const auto [r, p] = place.first->second;
                Piece& into = r < model.renderers.size() ? model.renderers[r].pieces[p] : def.pieces[p];
                const int first = static_cast<int>(into.positions.size() / 3);
                auto append = [](std::vector<float>& to, const std::vector<float>& from) { to.insert(to.end(), from.begin(), from.end()); };
                append(into.positions, piece.positions);
                append(into.normals, piece.normals);
                append(into.tangents, piece.tangents);
                append(into.uvs, piece.uvs);
                for (const int index : piece.triangles) into.triangles.push_back(first + index);
                continue;
            }
            def.pieces.push_back(std::move(piece));
            def.materials.push_back(std::move(surface));
        }
        if (!def.pieces.empty()) model.renderers.push_back(std::move(def));
    }
    if (model.renderers.empty()) throw std::runtime_error("fbx: no mesh inside");
    // shortcut: one led cable per card, needs stops named after their socket once a card has several
    for (ConnectorDef& c : model.connectors)
        if (c.marker && !stops.empty())
        {
            for (auto stop = stops.rbegin(); stop != stops.rend(); ++stop) c.route.push_back(stop->second);
            break;
        }
}
