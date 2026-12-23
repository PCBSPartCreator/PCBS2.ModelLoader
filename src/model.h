// Reads the extractor's output (manifest.json and .pmsh) or an FBX named by the manifest. No Unity or IL2CPP here, so it can be tested alone.
#pragma once
#include <math.h>
#include <cmath>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <array>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include <filesystem>

inline FILE* OpenModelFile(const std::string& path)
{
#ifdef _WIN32
    FILE* file = nullptr;
    _wfopen_s(&file, std::filesystem::u8path(path).c_str(), L"rb");
    return file;
#else
    return fopen(path.c_str(),"rb");
#endif
}

struct Json
{
    std::string str;                        // strings, and numbers or literals as written
    std::vector<Json> items;
    std::map<std::string, Json> fields;
    bool isString = false;

    const Json& operator[](const char* name) const
    {
        const auto found = fields.find(name);
        if (found == fields.end())
            throw std::runtime_error(std::string("manifest: missing ") + name);
        return found->second;
    }
    float Number() const { return static_cast<float>(atof(str.c_str())); }
    std::string Optional() const { return isString ? str : std::string(); }  // null becomes ""
    void Floats(float* out, size_t count) const
    {
        if (items.size() != count)
            throw std::runtime_error("manifest: wrong array length");
        for (size_t i = 0; i < count; ++i)
            out[i] = items[i].Number();
    }
};

// Only as much JSON as System.Text.Json writes for the manifest, plus // comments for those written by hand.
// Use ASCII identifiers. Unicode escapes decode to '?'.
inline Json ParseJson(const char*& p, int depth = 0)
{
    auto skip = [&]
    {
        for (;; ++p)
        {
            if (*p == '/' && p[1] == '/') while (*p && *p != '\n') ++p;
            if (*p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') return;
        }
    };
    auto fail = [] { throw std::runtime_error("manifest: not valid JSON"); };
    auto text = [&]
    {
        std::string out;
        if (*p != '"') fail();
        for (++p; *p != '"'; ++p)
        {
            if (!*p) fail();
            if (*p != '\\') { out += *p; continue; }
            if (!*++p) fail();
            if (*p == 'u')
            {
                for (int i = 0; i < 4; ++i)
                    if (!*++p) fail();
                out += '?';
            }
            else
                out += *p == 'n' ? '\n' : *p == 't' ? '\t' : *p;
        }
        ++p;
        return out;
    };

    Json value;
    if (depth > 16) fail();
    skip();
    if (*p == '{' || *p == '[')
    {
        const bool object = *p++ == '{';
        const char end = object ? '}' : ']';
        for (skip(); *p != end; skip())
        {
            if (object)
            {
                const std::string name = text();
                skip();
                if (*p++ != ':') fail();
                value.fields[name] = ParseJson(p, depth + 1);
            }
            else
                value.items.push_back(ParseJson(p, depth + 1));
            skip();
            if (*p == ',') ++p;
            else if (*p != end) fail();
        }
        ++p;
    }
    else if (*p == '"')
    {
        value.str = text();
        value.isString = true;
    }
    else
    {
        while (*p && !strchr(",]} \r\n\t", *p)) value.str += *p++;
        if (value.str.empty()) fail();
    }
    return value;
}

inline std::vector<char> ReadFileBytes(const std::string& path)
{
    FILE* file = OpenModelFile(path);
    if (!file)
        throw std::runtime_error("Missing " + path);
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    std::vector<char> data(size > 0 ? size : 0);
    const bool ok = size >= 0 && fread(data.data(), 1, data.size(), file) == data.size();
    fclose(file);
    if (!ok)
        throw std::runtime_error("Cannot read " + path);
    return data;
}

// One submesh with only the vertices it uses. One object per submesh keeps it at one material each.
struct Piece
{
    std::vector<float> positions, normals, tangents, uvs;  // 3, 3, 4, 2 floats per vertex
    std::vector<int> triangles;
};

inline std::vector<Piece> ParseMesh(const std::vector<char>& data)
{
    size_t at = 0;
    auto take = [&](size_t bytes)
    {
        if (bytes > data.size() - at) throw std::runtime_error("pmsh: file too short");
        const char* result = data.data() + at;
        at += bytes;
        return result;
    };
    auto number = [&] { int v; memcpy(&v, take(4), 4); return v; };

    if (memcmp(take(4), "PMSH", 4) || number() != 1) throw std::runtime_error("pmsh: not a version 1 mesh");
    const int count = number(), flags = number(), subCount = number();
    if (count <= 0 || count > 2000000 || subCount <= 0 || subCount > 64) throw std::runtime_error("pmsh: bad header");

    auto floats = [&](int perVertex, bool present)
    {
        std::vector<float> out;
        if (present)
        {
            out.resize(static_cast<size_t>(count) * perVertex);
            memcpy(out.data(), take(out.size() * 4), out.size() * 4);
            for (float value : out)
                if (!std::isfinite(value)) throw std::runtime_error("pmsh: non-finite vertex data");
        }
        return out;
    };
    const auto positions = floats(3, true), normals = floats(3, (flags & 1) != 0),
        tangents = floats(4, (flags & 2) != 0), uvs = floats(2, (flags & 4) != 0);
    floats(2, (flags & 8) != 0);    // second UV set, unused

    std::vector<Piece> pieces(subCount);
    for (Piece& piece : pieces)
    {
        const int indexCount = number();
        if (indexCount < 0 || indexCount % 3 || indexCount > 6000000) throw std::runtime_error("pmsh: bad index count");
        std::vector<int> remap(count, -1);
        for (int i = 0; i < indexCount; ++i)
        {
            const int old = number();
            if (old < 0 || old >= count) throw std::runtime_error("pmsh: index out of range");
            if (remap[old] < 0)
            {
                remap[old] = static_cast<int>(piece.positions.size() / 3);
                auto copy = [old](const std::vector<float>& from, std::vector<float>& to, int n)
                {
                    if (!from.empty()) to.insert(to.end(), from.begin() + old * n, from.begin() + (old + 1) * n);
                };
                copy(positions, piece.positions, 3);
                copy(normals, piece.normals, 3);
                copy(tangents, piece.tangents, 4);
                copy(uvs, piece.uvs, 2);
            }
            piece.triangles.push_back(remap[old]);
        }
    }
    return pieces;
}

struct Transform3 { float position[3], rotation[4], scale[3]; };

// No hue: all channels within a tenth of the brightest. Black counts too, it shows nothing either way.
inline bool IsWhite(const float* c)
{
    const float high = (std::max)({ c[0], c[1], c[2] }), low = (std::min)({ c[0], c[1], c[2] });
    return high - low <= .1f * high;
}

struct MaterialDef
{
    bool matteMask = false;
    bool fromFbx = false;
    bool clear = false;         // see-through, only read from an FBX
    float metallic=-1, smoothness=-1;
    std::string baseColor, normal, mask, emissive;  // file names, "" when absent
    std::string roughness;      // an FBX's own picture, takes the place of the mask's smoothness
    float tint[4], emissiveColor[4], normalScale, alphaCutoff;  // alphaCutoff 0: opaque
};

struct RendererDef
{
    std::string source;
    int fan;                    // index into Model::fans, -1 when it does not spin
    Transform3 transform;
    std::vector<Piece> pieces;
    std::vector<MaterialDef> materials;
};

struct CableStop { float position[3], rotation[4]; };   // the cable passes here along its +z

struct ConnectorDef
{
    std::string name;
    float position[3];
    float contact[3] = {};
    bool hasContact = false, rootRotation = false;
    float rotation[4] = {};
    bool turned = false;
    bool measured = false;              // a power supply's: the rotation is the plug's own, in root space
    int pins = 0;                       // of the housing of a power supply's socket
    bool split = false;                 // the board socket has a second half of 10 pins, centred at "tail"
    float tail[2] = {};
    int tailTurn = 0;                   // quarter turns, like the plug's
    bool marker = false;                // from an FBX: the rotations turn the base part's socket, which points up
    std::vector<CableStop> route;       // last stops before the plug, in root space, from the far end
};

// Rotations as Unity writes them: x, y, z, w.
inline void Multiply(const float* a, const float* b, float* out)
{
    const float r[4] = {
        a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
        a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
        a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
        a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2] };
    memcpy(out, r, sizeof(r));
}

// a seen from "from": inverse(from) * a.
inline void Relative(const float* from, const float* a, float* out)
{
    const float inverse[4] = { -from[0], -from[1], -from[2], from[3] };
    Multiply(inverse, a, out);
}

struct FanDef
{
    std::string name;
    float position[3];
};

struct Model
{
    std::vector<FanDef> fans;
    std::vector<RendererDef> renderers;
    std::vector<ConnectorDef> connectors;
    std::vector<std::string> partIds;
    int cpuSockets = 0;                 // power supplies: so many of the first 8-pin sockets are printed "CPU"
    std::map<std::string, std::vector<char>> images;    // pictures inside an FBX, named "@0", "@1" ...
    std::vector<std::string> notes;     // for the log
    std::vector<std::string> keep;      // objects of the base part that stay visible
    bool localRotor = false;
    bool oneDrive = false;              // all fans follow the same rotator of the base part and turn the same way
    bool noPowerAdapter = false;        // the game must not plug its 16-pin to 8-pin adapter in by itself
    float fanSpeed = 1;                 // how much faster than the base part's fans ours turn
    bool pcbs1Spin = false;             // like PCBS1: the base rotor hidden, our whole rotor turns with it, no blur
    std::string anchorTarget;   // base renderer the anchor sits on, "" when both roots are laid over each other
    float anchorCentre[3];      // centre of the anchor mesh, relative to the prefab root
    float offset[3];            // added on top, in root space
    bool hasCollider;           // the part's own collision box, in root space
    float colliderCentre[3], colliderSize[3];
    bool hasLedColour = false, ownColour = false;    // PCBS1's LED colour; whether an RGB part starts in it
    float ledColour[3];
};

#include "Models/FbxModel.h"

// Where a point of a mesh lands relative to the prefab root: scale, rotate, move.
inline void Place(const Transform3& t, const float* point, float* out)
{
    const float v[3] = { point[0] * t.scale[0], point[1] * t.scale[1], point[2] * t.scale[2] };
    const float x = t.rotation[0], y = t.rotation[1], z = t.rotation[2], w = t.rotation[3];
    // v' = v + 2w(q x v) + 2 q x (q x v)
    const float cx = y * v[2] - z * v[1], cy = z * v[0] - x * v[2], cz = x * v[1] - y * v[0];
    out[0] = t.position[0] + v[0] + 2 * (w * cx + y * cz - z * cy);
    out[1] = t.position[1] + v[1] + 2 * (w * cy + z * cx - x * cz);
    out[2] = t.position[2] + v[2] + 2 * (w * cz + x * cy - y * cx);
}

// Cheap: enough to know which parts a folder is for, without reading any mesh.
// "...\models\ID\" keeps its pictures in "...\textures\ID\".
inline std::string TextureDir(std::string dir)
{
    const size_t at = dir.rfind("\\models\\");
    if (at != std::string::npos)
        dir.replace(at, 8, "\\textures\\");
    return dir;
}

inline std::vector<std::string> FbxFiles(const std::string& dir)
{
    std::vector<std::string> names;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(std::filesystem::u8path(dir), ec), end; !ec && it != end; it.increment(ec))
    {
        std::string type = it->path().extension().u8string();
        for (char& c : type) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        if (type == ".fbx") names.push_back(it->path().filename().u8string());
    }
    return names;
}

inline bool HasManifest(const std::string& dir)
{
    std::error_code ec;
    return std::filesystem::is_regular_file(std::filesystem::u8path(dir + "manifest.json"), ec);
}

// Hand-written manifests use plain names; turn them into the entries the exporter writes.
// "sockets" stays for LoadModel, which knows the model by then.
inline void ReadPlainNames(Json& root)
{
    const char* known[] = { "id", "model", "move", "ledColor", "powerAdapter", "sockets", "formatVersion", "partIds", "fbx", "transform",
        "noPowerAdapter", "fanSpeed", "sliGroup", "ownColour", "fans", "connectors", "collider", "keep", "anchor", "localRotor", "pcbs1Spin", "pcbs1Mark" };
    for (const auto& field : root.fields)
        if (std::none_of(std::begin(known), std::end(known), [&](const char* k) { return field.first == k; }))
            throw std::runtime_error("manifest: unknown entry \"" + field.first + "\"");
    auto plain = [](const std::string& s) { Json value; value.str = s; return value; };
    auto has = [&](const char* name) { return root.fields.count(name) != 0; };
    if (has("id")) { root.fields["partIds"].items = { root["id"] }; }
    if (has("model")) root.fields["fbx"] = root["model"];
    if (has("powerAdapter"))
    {
        const std::string value = root["powerAdapter"].str;
        if (value != "true" && value != "false") throw std::runtime_error("manifest: powerAdapter must be true or false");
        root.fields["noPowerAdapter"] = plain(value == "false" ? "true" : "false");
    }
    if (has("move"))
    {
        float mm[3];
        root["move"].Floats(mm, 3);
        root.fields["transform"].fields["offset"].items = { plain(std::to_string(mm[0] / 200)), plain(std::to_string(mm[1] / 200)), plain(std::to_string(-mm[2] / 200)) };
    }
    if (has("ledColor") && root["ledColor"].isString)
    {
        const std::string hex = root["ledColor"].str;
        if (hex.size() != 7 || hex[0] != '#' || hex.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos)
            throw std::runtime_error("manifest: ledColor must look like \"#FF8800\"");
        const unsigned long v = strtoul(hex.c_str() + 1, nullptr, 16);
        Json colour;
        for (int shift = 16; shift >= 0; shift -= 8) colour.items.push_back(plain(std::to_string((v >> shift & 255) / 255.f)));
        root.fields["ledColor"] = colour;
        root.fields["ownColour"] = plain("true");
    }
}

// Millimetres and axes as Blender shows them. A socket is named by its pins, "8pin_1" and "8pin_2" when there are several.
inline std::vector<ConnectorDef> ReadSockets(const Json& sockets)
{
    const float h = .70710678f;
    const std::map<std::string, std::array<float, 4>> directions = { { "top", { 0, 0, 0, 1 } }, { "bottom", { 1, 0, 0, 0 } },
        { "fans", { -h, 0, 0, h } }, { "backplate", { h, 0, 0, h } }, { "bracket", { 0, h, 0, h } }, { "end", { 0, -h, 0, h } } };
    auto place = [](const Json& mm, float* out) { mm.Floats(out, 3); out[0] /= 200; out[1] /= 200; out[2] /= -200; };
    std::vector<ConnectorDef> out;
    for (const auto& field : sockets.fields)
    {
        ConnectorDef c;
        c.name = field.first;
        const std::string where = "manifest: socket \"" + c.name + "\": ";
        c.marker = c.name.find("pin") != std::string::npos && atoi(c.name.c_str()) > 0;
        if (!c.marker && c.name.compare(0, 4, "HDMI")) throw std::runtime_error(where + "use a name like 16pin, 8pin_1 or HDMI");
        for (const auto& entry : field.second.fields)
            if (entry.first != "position" && entry.first != "direction" && entry.first != "cable")
                throw std::runtime_error(where + "unknown entry \"" + entry.first + "\"");
        place(field.second["position"], c.position);
        const auto& given = field.second.fields;
        const auto turn = directions.find(given.count("direction") ? field.second["direction"].str : "top");
        if (turn == directions.end()) throw std::runtime_error(where + "direction must be top, bottom, fans, backplate, bracket or end");
        std::copy(turn->second.begin(), turn->second.end(), c.rotation);
        if (given.count("cable"))
            for (const Json& point : field.second["cable"].items)
            {
                CableStop stop;
                place(point, stop.position);
                const auto way = point.fields.count("direction") ? directions.find(point["direction"].str) : turn;    // the socket's own by default
                if (way == directions.end()) throw std::runtime_error(where + "a cable point's direction must be top, bottom, fans, backplate, bracket or end");
                std::copy(way->second.begin(), way->second.end(), stop.rotation);
                c.route.insert(c.route.begin(), stop);      // listed from the socket, kept towards it
            }
        out.push_back(c);
    }
    return out;
}

// model.ini says the same as a hand-written manifest, for people who do not know JSON. Upper and lower case are the same.
inline Json ReadIni(const char* p)
{
    auto trim = [](std::string s)
    {
        const size_t from = s.find_first_not_of(" \t\r"), to = s.find_last_not_of(" \t\r");
        return from == std::string::npos ? std::string() : s.substr(from, to - from + 1);
    };
    auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c))); return s; };
    Json root, * socket = nullptr;
    std::map<Json*, std::map<int, Json>> cables;
    bool card = false;
    for (int line = 1; *p; ++line)
    {
        auto fail = [&](const std::string& what) { throw std::runtime_error("model.ini, line " + std::to_string(line) + ": " + what); };
        const char* end = p + strcspn(p, "\n");
        std::string text(p, end);
        p = *end ? end + 1 : end;
        text = trim(text.substr(0, text.find(';')));
        if (text.empty()) continue;
        if (text[0] == '[')
        {
            if (text.back() != ']') fail("] is missing");
            const std::string name = trim(text.substr(1, text.size() - 2)), section = lower(name);
            card = section == "card";
            socket = nullptr;
            if (card) continue;
            if (section.compare(0, 7, "socket ")) fail("unknown section [" + name + "], use [Card] or [Socket 16pin]");
            std::string pins = trim(section.substr(7));
            if (!pins.compare(0, 4, "hdmi")) pins.replace(0, 4, "HDMI");
            auto& sockets = root.fields["sockets"].fields;
            if (sockets.count(pins)) fail("[" + name + "] is there twice, number them like [Socket 8pin_1]");
            socket = &sockets[pins];
            continue;
        }
        const size_t equals = text.find('=');
        if (equals == std::string::npos) fail("= is missing");
        const std::string name = trim(text.substr(0, equals)), key = lower(name), value = trim(text.substr(equals + 1));
        if (value.empty()) fail(name + " has no value");
        Json entry;
        entry.str = value;
        entry.isString = true;
        auto point = [&](bool directed = false)
        {
            Json out;
            const char* at = value.c_str();
            for (;;)
            {
                char* after;
                Json number;
                const double v = strtod(at, &after);
                if (after == at || !std::isfinite(v)) break;
                number.str.assign(at, size_t(after - at));
                out.items.push_back(number);
                at = after + strspn(after, " \t");
                if (*at != ',') break;
                ++at;
                if (!directed || out.items.size() != 3) continue;
                Json way;
                way.str = lower(trim(at));
                way.isString = true;
                out.fields["direction"] = way;
                at += strlen(at);
                break;
            }
            if (*at || out.items.size() != 3) fail(name + " needs three numbers like 80.3, -2.7, 10 (decimals with a point)");
            return out;
        };
        if (card && key == "id") root.fields["id"] = entry;
        else if (card && key == "model") root.fields["model"] = entry;
        else if (card && key == "sligroup") { entry.str = lower(value); root.fields["sliGroup"] = entry; }
        else if (card && key == "ledcolor") root.fields["ledColor"] = entry;
        else if (card && key == "move") root.fields["move"] = point();
        else if (card && key == "fanspeed")
        {
            char* after;
            const double v = strtod(value.c_str(), &after);
            if (*after || !(v >= .1 && v <= 3)) fail(name + " must be a number from 0.1 to 3 (decimals with a point)");
            entry.isString = false;
            root.fields["fanSpeed"] = entry;
        }
        else if (card && key == "poweradapter")
        {
            const std::string word = lower(value);
            if (word != "yes" && word != "no") fail(name + " must be yes or no");
            entry.str = word == "yes" ? "true" : "false";
            entry.isString = false;
            root.fields["powerAdapter"] = entry;
        }
        else if (socket && key == "position") socket->fields["position"] = point();
        else if (socket && key == "direction") { entry.str = lower(value); socket->fields["direction"] = entry; }
        else if (socket && !key.compare(0, 5, "cable") && key.find_first_not_of("0123456789", 5) == std::string::npos)
            cables[socket][atoi(key.c_str() + 5)] = point(true);
        else fail("unknown entry " + name);
    }
    for (auto& cable : cables)
        for (auto& stop : cable.second) cable.first->fields["cable"].items.push_back(stop.second);
    return root;
}

// A folder with a single FBX needs no manifest: the part ID is then the name of the folder around "models".
inline Json LoadManifest(const std::string& dir)
{
    Json root;
    std::error_code ec;
    if (std::filesystem::is_regular_file(std::filesystem::u8path(dir + "model.ini"), ec))
    {
        std::vector<char> text = ReadFileBytes(dir + "model.ini");      // goes before a manifest.json
        text.push_back('\0');
        root = ReadIni(text.data() + (strncmp(text.data(), "\xEF\xBB\xBF", 3) ? 0 : 3));
    }
    else if (HasManifest(dir))
    {
        std::vector<char> text = ReadFileBytes(dir + "manifest.json");
        text.push_back('\0');
        const char* p = text.data();
        if (!strncmp(p, "\xEF\xBB\xBF", 3)) p += 3;      // Notepad may put a mark in front
        try { root = ParseJson(p); }
        catch (const std::exception& e)
        {
            throw std::runtime_error(std::string(e.what()) + ", look at line " + std::to_string(1 + std::count(const_cast<const char*>(text.data()), p, '\n')));
        }
    }
    const bool exported = root.fields.count("renderers") != 0;
    if ((exported || root.fields.count("formatVersion")) && root["formatVersion"].Number() != 1)
        throw std::runtime_error("manifest: unknown formatVersion");
    if (exported) return root;
    ReadPlainNames(root);
    auto text = [](const std::string& s) { Json value; value.str = s; value.isString = true; return value; };
    if (!root.fields.count("fbx"))
    {
        const auto files = FbxFiles(dir);
        if (files.size() != 1)
            throw std::runtime_error(files.empty() ? "no FBX in the models folder" : "several FBX files in the models folder, keep one");
        root.fields["fbx"] = text(files[0]);
    }
    if (!root.fields.count("partIds"))
        root.fields["partIds"].items.push_back(text(std::filesystem::u8path(dir).parent_path().parent_path().filename().u8string()));
    return root;
}

// Both games lay a part out in nearly the same root space. An anchor, where the manifest names one, takes up the rest.
inline Model LoadModel(const std::string& dir)
{
    const Json root = LoadManifest(dir);

    // File names come from a file, so keep them inside the model folder.
    auto inside = [](std::string name)
    {
        if (name.find_first_of("\\/:") != std::string::npos) throw std::runtime_error("manifest: path in file name");
        return name;
    };

    // With an FBX a hand-written manifest may leave out what does not apply.
    const bool fbx = root.fields.count("fbx") != 0;
    auto part = [&](const char* name) -> const Json&
    {
        static const Json none;
        return fbx && !root.fields.count(name) ? none : root[name];
    };

    Model model = {};
    if (!fbx || root.fields.count("transform")) root["transform"]["offset"].Floats(model.offset, 3);
    const Json& collider = part("collider");
    model.hasCollider = !collider.fields.empty();
    if (model.hasCollider)
    {
        collider["center"].Floats(model.colliderCentre, 3);
        collider["size"].Floats(model.colliderSize, 3);
    }
    for (const Json& id : root["partIds"].items)
        model.partIds.push_back(id.str);
    const Json& anchor = part("anchor");
    std::string anchorSource;
    if (!anchor.fields.empty())
    {
        anchorSource = anchor["source"].str;
        model.anchorTarget = anchor["target"].str;
    }
    bool anchored = anchorSource.empty();
    if (root.fields.count("ledColor") && !root["ledColor"].items.empty())
    {
        root["ledColor"].Floats(model.ledColour, 3);
        model.hasLedColour = true;
    }
    model.ownColour = root.fields.count("ownColour") && root["ownColour"].str == "true";
    model.noPowerAdapter = root.fields.count("noPowerAdapter") && root["noPowerAdapter"].str == "true";
    if (root.fields.count("fanSpeed"))
    {
        model.fanSpeed = static_cast<float>(root["fanSpeed"].Number());
        if (!(model.fanSpeed >= .1f && model.fanSpeed <= 3)) throw std::runtime_error("manifest: fanSpeed must be a number from 0.1 to 3");
    }
    model.localRotor = root.fields.count("localRotor") && root["localRotor"].str == "true";
    model.pcbs1Spin = root.fields.count("pcbs1Spin") && root["pcbs1Spin"].str == "true";
    if (root.fields.count("keep"))
        for (const Json& k : root["keep"].items)
            model.keep.push_back(k.str);
    if (fbx)
    {
        ReadFbx(ReadFileBytes(dir + inside(root["fbx"].str)), model, !root.fields.count("ledColor"));
        for (RendererDef& r : model.renderers)
            for (MaterialDef& m : r.materials)
            {
                for (std::string* picture : { &m.baseColor, &m.normal, &m.roughness })
                {
                    std::error_code ec;
                    if (picture->empty() || (*picture)[0] == '@' || std::filesystem::is_regular_file(std::filesystem::u8path(TextureDir(dir) + *picture), ec)) continue;
                    const std::string note = "picture " + *picture + " is neither in the FBX nor in the textures folder";
                    if (std::find(model.notes.begin(), model.notes.end(), note) == model.notes.end()) model.notes.push_back(note);
                    picture->clear();
                }
            }
        model.oneDrive = !root.fields.count("fans");
        if (root.fields.count("connectors")) model.connectors.clear();      // the manifest has the last word
        if (root.fields.count("sockets")) model.connectors = ReadSockets(root["sockets"]);
    }
    for (const Json& f : part("fans").items)
    {
        FanDef fan;
        fan.name = f["name"].str;
        f["position"].Floats(fan.position, 3);
        model.fans.push_back(fan);
    }
    for (const Json& r : part("renderers").items)
    {
        RendererDef def;
        def.source = r["source"].str;
        def.fan = -1;
        for (size_t i = 0; i < model.fans.size(); ++i)
            if (r["fan"].Optional() == model.fans[i].name)
                def.fan = static_cast<int>(i);
        r["position"].Floats(def.transform.position, 3);
        r["rotation"].Floats(def.transform.rotation, 4);
        r["scale"].Floats(def.transform.scale, 3);
        def.pieces = ParseMesh(ReadFileBytes(dir + inside(r["mesh"].str)));
        for (const Json& m : r["materials"].items)
        {
            MaterialDef material;
            auto channel=[&](const char* name) {
                auto it=m.fields.find(name);
                if(it==m.fields.end() || it->second.str=="null" || it->second.isString || it->second.str.empty()) return -1.f;
                const float v=it->second.Number();
                return v>=0 && v<=1 ? v : -1.f;
            };
            material.metallic=channel("uniformMetallic");
            material.smoothness=channel("uniformSmoothness");
            material.matteMask = m.fields.count("matteMask") && m["matteMask"].str == "true";
            material.baseColor = inside(m["baseColor"].Optional());
            material.normal = inside(m["normal"].Optional());
            material.mask = inside(m["mask"].Optional());
            material.emissive = inside(m["emissive"].Optional());
            m["baseColorTint"].Floats(material.tint, 4);
            m["emissiveColor"].Floats(material.emissiveColor, 4);
            material.normalScale = m["normalScale"].Number();
            material.alphaCutoff = m["alphaCutoff"].Number();    // "null" reads as 0
            def.materials.push_back(material);
        }
        if (def.materials.empty()) throw std::runtime_error("manifest: renderer without material");
        if (!anchorSource.empty() && def.source == anchorSource)
        {
            float centre[3];
            for (int axis = 0; axis < 3; ++axis)
            {
                float low = 1e30f, high = -1e30f;
                for (const Piece& piece : def.pieces)
                    for (size_t i = axis; i < piece.positions.size(); i += 3)
                    {
                        low = piece.positions[i] < low ? piece.positions[i] : low;
                        high = piece.positions[i] > high ? piece.positions[i] : high;
                    }
                if (low > high) throw std::runtime_error("manifest: empty anchor mesh");
                centre[axis] = (low + high) / 2;
            }
            Place(def.transform, centre, model.anchorCentre);
            anchored = true;
        }
        model.renderers.push_back(std::move(def));
    }
    for (const Json& c : part("connectors").items)
    {
        ConnectorDef connector;
        connector.name = c["name"].str;
        c["position"].Floats(connector.position, 3);
        connector.rootRotation = c.fields.count("rotationSpace") && c["rotationSpace"].str == "root";
        if (c.fields.count("contact") && c["contact"].items.size() == 3)
        {
            c["contact"].Floats(connector.contact, 3);
            connector.hasContact = true;
        }
        if (c.fields.count("rotation"))
        {
            c["rotation"].Floats(connector.rotation, 4);
            connector.turned = true;
        }
        if (c.fields.count("cableRoute"))
            for (const Json& s : c["cableRoute"].items)
            {
                CableStop stop;
                s["position"].Floats(stop.position, 3);
                s["rotation"].Floats(stop.rotation, 4);
                connector.route.push_back(stop);
            }
        model.connectors.push_back(connector);
    }
    if (!anchored) throw std::runtime_error("manifest: no anchor " + anchorSource);
    return model;
}
