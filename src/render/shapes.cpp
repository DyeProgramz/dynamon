#include "render/shapes.h"

#include "graphics/renderer.h"
#include "math/evogine_math.h"
#include "resource/asset_manager.h"
#include "resource/shader_program.h"
#include "resource/texture.h"

#include "compiled/warning_off.h"
#include <array>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>
#include "compiled/warning_on.h"

namespace dynamon::render
{
namespace
{
struct Vertex
{
    FVec3 position;
    FVec3 normal;
    FVec2 uv;
    FVec4 tangent;
};

std::array<resource::AssetProxy<resource::Mesh>, static_cast<size_t>(Shape::Count)> shapes;
std::unordered_map<UInt64, resource::AssetProxy<resource::Material>> materialCache;
UInt32 materialCounter = 0;

resource::AssetProxy<resource::Mesh> Upload(
    const std::string &name, const std::vector<Vertex> &vertices, const std::vector<UInt32> &indices
)
{
    const VertexLayout layout{
        {VertexAttribute{VertexAttribute::Semantic::Position, VertexAttribute::Type::Float3},
         VertexAttribute{VertexAttribute::Semantic::Normal, VertexAttribute::Type::Float3},
         VertexAttribute{VertexAttribute::Semantic::UV, VertexAttribute::Type::Float2},
         VertexAttribute{VertexAttribute::Semantic::Tangent, VertexAttribute::Type::Float4}}
    };
    static_assert(sizeof(Vertex) == sizeof(Float) * 12);
    resource::Mesh *mesh = graphics::Renderer::GetInstance()->SetupMesh(
        reinterpret_cast<const Byte *>(vertices.data()),
        static_cast<UInt32>(vertices.size() * sizeof(Vertex)),
        reinterpret_cast<const Byte *>(indices.data()), static_cast<UInt32>(indices.size()),
        graphics::IndexType::UnsignedInt, layout
    );
    return resource::AssetManager::GetInstance()->AddAsset<resource::Mesh>(
        resource::AssetPath(name), mesh
    );
}

// Adds a quad (a, b, c, d counter-clockwise seen from the normal side).
void AddQuad(
    std::vector<Vertex> &vertices, std::vector<UInt32> &indices, const FVec3 &a, const FVec3 &b,
    const FVec3 &c, const FVec3 &d, const FVec3 &normal, const FVec3 &tangent
)
{
    const UInt32 base = static_cast<UInt32>(vertices.size());
    const FVec4 t{tangent, 1.0f};
    vertices.push_back({a, normal, {0, 0}, t});
    vertices.push_back({b, normal, {1, 0}, t});
    vertices.push_back({c, normal, {1, 1}, t});
    vertices.push_back({d, normal, {0, 1}, t});
    // evogine treats clockwise-seen-from-outside as front facing (see its sphere winding)
    indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
}

resource::AssetProxy<resource::Mesh> BuildBox()
{
    std::vector<Vertex> v;
    std::vector<UInt32> i;
    const Float h = 0.5f;
    // +Y
    AddQuad(v, i, {-h, h, -h}, {h, h, -h}, {h, h, h}, {-h, h, h}, {0, 1, 0}, {1, 0, 0});
    // -Y
    AddQuad(v, i, {-h, -h, h}, {h, -h, h}, {h, -h, -h}, {-h, -h, -h}, {0, -1, 0}, {1, 0, 0});
    // +X
    AddQuad(v, i, {h, -h, -h}, {h, -h, h}, {h, h, h}, {h, h, -h}, {1, 0, 0}, {0, 0, 1});
    // -X
    AddQuad(v, i, {-h, -h, h}, {-h, -h, -h}, {-h, h, -h}, {-h, h, h}, {-1, 0, 0}, {0, 0, -1});
    // +Z
    AddQuad(v, i, {h, -h, h}, {-h, -h, h}, {-h, h, h}, {h, h, h}, {0, 0, 1}, {-1, 0, 0});
    // -Z
    AddQuad(v, i, {-h, -h, -h}, {h, -h, -h}, {h, h, -h}, {-h, h, -h}, {0, 0, -1}, {1, 0, 0});
    return Upload("dynamon_box", v, i);
}

resource::AssetProxy<resource::Mesh> BuildSphere(const std::string &name, const Bool inside_out)
{
    constexpr UInt32 LON = 24;
    constexpr UInt32 LAT = 16;
    const Float r = 0.5f;
    std::vector<Vertex> v;
    std::vector<UInt32> i;
    for (UInt32 lat = 0; lat <= LAT; ++lat)
    {
        const Float fv = static_cast<Float>(lat) / LAT;
        const Float phi = (fv - 0.5f) * math::PI;
        for (UInt32 lon = 0; lon <= LON; ++lon)
        {
            const Float fu = static_cast<Float>(lon) / LON;
            const Float theta = fu * 2.0f * math::PI;
            FVec3 n{std::cos(phi) * std::cos(theta), std::sin(phi), -std::cos(phi) * std::sin(theta)};
            const FVec3 p = n * r;
            if (inside_out)
            {
                n = -n;
            }
            v.push_back({p, n, {fu, fv}, {-std::sin(theta), 0.0f, -std::cos(theta), 1.0f}});
        }
    }
    const UInt32 row = LON + 1;
    for (UInt32 lat = 0; lat < LAT; ++lat)
    {
        for (UInt32 lon = 0; lon < LON; ++lon)
        {
            const UInt32 a = lat * row + lon;
            const UInt32 b = a + 1;
            const UInt32 c = b + row;
            const UInt32 d = a + row;
            if (inside_out)
            {
                i.insert(i.end(), {a, b, c, a, c, d});
            }
            else
            {
                i.insert(i.end(), {a, c, b, a, d, c});
            }
        }
    }
    return Upload(name, v, i);
}

// Cylinder or cone along Y from -0.5 to 0.5 with capped ends.
resource::AssetProxy<resource::Mesh> BuildCylinder(const std::string &name, const Float top_radius)
{
    constexpr UInt32 SEG = 20;
    const Float bottom_radius = 0.5f;
    std::vector<Vertex> v;
    std::vector<UInt32> i;
    const Float slope = (bottom_radius - top_radius); // over height 1
    for (UInt32 s = 0; s <= SEG; ++s)
    {
        const Float f = static_cast<Float>(s) / SEG;
        const Float a = f * 2.0f * math::PI;
        const FVec3 dir{std::cos(a), 0.0f, -std::sin(a)};
        const FVec3 n = math::GetNormalized(FVec3{dir.x, slope, dir.z});
        const FVec4 t{-std::sin(a), 0.0f, -std::cos(a), 1.0f};
        v.push_back({FVec3{dir.x * bottom_radius, -0.5f, dir.z * bottom_radius}, n, {f, 0}, t});
        v.push_back({FVec3{dir.x * top_radius, 0.5f, dir.z * top_radius}, n, {f, 1}, t});
    }
    for (UInt32 s = 0; s < SEG; ++s)
    {
        const UInt32 a = s * 2;
        const UInt32 b = a + 1;
        const UInt32 c = a + 3;
        const UInt32 d = a + 2;
        i.insert(i.end(), {a, b, c, a, c, d});
    }
    // caps
    const auto add_cap = [&](const Float y, const Float radius, const Float ny)
    {
        if (radius <= 0.0001f)
        {
            return;
        }
        const UInt32 center = static_cast<UInt32>(v.size());
        v.push_back({FVec3{0, y, 0}, FVec3{0, ny, 0}, {0.5f, 0.5f}, {1, 0, 0, 1}});
        for (UInt32 s = 0; s <= SEG; ++s)
        {
            const Float a = static_cast<Float>(s) / SEG * 2.0f * math::PI;
            v.push_back(
                {FVec3{std::cos(a) * radius, y, -std::sin(a) * radius}, FVec3{0, ny, 0},
                 {0.5f + std::cos(a) * 0.5f, 0.5f + std::sin(a) * 0.5f},
                 {1, 0, 0, 1}}
            );
        }
        for (UInt32 s = 0; s < SEG; ++s)
        {
            if (ny > 0)
            {
                i.insert(i.end(), {center, center + 2 + s, center + 1 + s});
            }
            else
            {
                i.insert(i.end(), {center, center + 1 + s, center + 2 + s});
            }
        }
    };
    add_cap(0.5f, top_radius, 1.0f);
    add_cap(-0.5f, bottom_radius, -1.0f);
    return Upload(name, v, i);
}

resource::AssetProxy<resource::Mesh> BuildRing(const std::string &name, const Float minor)
{
    constexpr UInt32 SEG = 48;
    constexpr UInt32 TUBE = 8;
    const Float major = 0.5f;
    std::vector<Vertex> v;
    std::vector<UInt32> i;
    for (UInt32 s = 0; s <= SEG; ++s)
    {
        const Float a = static_cast<Float>(s) / SEG * 2.0f * math::PI;
        const FVec3 dir{std::cos(a), 0.0f, -std::sin(a)};
        for (UInt32 t = 0; t <= TUBE; ++t)
        {
            const Float b = static_cast<Float>(t) / TUBE * 2.0f * math::PI;
            const FVec3 n = dir * std::cos(b) + FVec3{0, std::sin(b), 0};
            const FVec3 p = dir * major + n * minor;
            v.push_back({p, n, {static_cast<Float>(s) / SEG, static_cast<Float>(t) / TUBE},
                         {-std::sin(a), 0, -std::cos(a), 1}});
        }
    }
    const UInt32 row = TUBE + 1;
    for (UInt32 s = 0; s < SEG; ++s)
    {
        for (UInt32 t = 0; t < TUBE; ++t)
        {
            const UInt32 a = s * row + t;
            const UInt32 b = a + 1;
            const UInt32 c = b + row;
            const UInt32 d = a + row;
            i.insert(i.end(), {a, b, c, a, c, d});
        }
    }
    return Upload(name, v, i);
}

struct SharedTextures
{
    resource::AssetProxy<resource::ShaderProgram> shader;
    resource::AssetProxy<resource::Texture> white;
    resource::AssetProxy<resource::Texture> normal;
    resource::AssetProxy<resource::Texture> lut;
};

const SharedTextures &GetSharedTextures()
{
    static SharedTextures textures = []
    {
        auto *asset_manager = resource::AssetManager::GetInstance();
        SharedTextures t;
        t.shader = asset_manager->Load<resource::ShaderProgram>(
            resource::AssetPath("engine://shaders/gltf/3d_lit.shaderprogram")
        );
        t.white = asset_manager->Load<resource::Texture>(
            resource::AssetPath("engine://textures/default_white.png")
        );
        t.normal = asset_manager->Load<resource::Texture>(
            resource::AssetPath("engine://textures/default_normal.png")
        );
        t.lut = asset_manager->Load<resource::Texture>(
            resource::AssetPath("engine://textures/agx_lut.png")
        );
        return t;
    }();
    return textures;
}

resource::AssetProxy<resource::Material> CreateMaterial(
    const FVec3 &base, const FVec3 &emissive, const Float roughness, const Float metallic
)
{
    const SharedTextures &t = GetSharedTextures();
    auto *material = new resource::Material(t.shader);
    material->Set("uShadowNormalOffset", -1.0f);
    material->Set("uAgXLut", t.lut);
    material->Set("baseColorTexture", t.white);
    material->Set("uMaterial.baseColorFactor", FVec4{base, 1.0f});
    material->Set("metallicRoughnessTexture", t.white);
    material->Set("uMaterial.metallicFactor", metallic);
    material->Set("uMaterial.roughnessFactor", roughness);
    material->Set("normalTexture", t.normal);
    material->Set("uMaterial.normalScale", 1.0f);
    material->Set("uMaterial.occlusionStrength", 1.0f);
    material->Set("emissiveTexture", t.white);
    material->Set("uMaterial.emissiveFactor", emissive);
    material->Set("uMaterial.alphaCutoff", 0.0f);
    materialCounter += 1;
    return resource::AssetManager::GetInstance()->AddAsset<resource::Material>(
        resource::AssetPath("dynamon_material_" + std::to_string(materialCounter)), material
    );
}

UInt64 Quantize(const Float value, const Float scale)
{
    const Float clamped = value < 0.0f ? 0.0f : value;
    return static_cast<UInt64>(clamped * scale + 0.5f) & 0x3FF;
}
} // namespace

void InitializeShapes()
{
    shapes[static_cast<size_t>(Shape::Box)] = BuildBox();
    shapes[static_cast<size_t>(Shape::Sphere)] = BuildSphere("dynamon_sphere", false);
    shapes[static_cast<size_t>(Shape::Cylinder)] = BuildCylinder("dynamon_cylinder", 0.5f);
    shapes[static_cast<size_t>(Shape::Cone)] = BuildCylinder("dynamon_cone", 0.0f);
    shapes[static_cast<size_t>(Shape::Dome)] = BuildSphere("dynamon_dome", true);
    shapes[static_cast<size_t>(Shape::Ring)] = BuildRing("dynamon_ring", 0.04f);
    shapes[static_cast<size_t>(Shape::ThinRing)] = BuildRing("dynamon_thin_ring", 0.006f);
}

resource::AssetProxy<resource::Mesh> GetShape(const Shape shape)
{
    return shapes[static_cast<size_t>(shape)];
}

resource::AssetProxy<resource::Material> GetMaterial(const MaterialDesc &desc)
{
    // 6 values x 10 bits = 60 bits key
    const UInt64 key = Quantize(desc.color.x, 255.0f) | (Quantize(desc.color.y, 255.0f) << 10) |
                       (Quantize(desc.color.z, 255.0f) << 20) |
                       (Quantize(desc.emissive, 100.0f) << 30) |
                       (Quantize(desc.roughness, 100.0f) << 40) |
                       (Quantize(desc.metallic, 100.0f) << 50);
    if (const auto it = materialCache.find(key); it != materialCache.end())
    {
        return it->second;
    }
    auto material =
        CreateMaterial(desc.color, desc.color * desc.emissive, desc.roughness, desc.metallic);
    materialCache.emplace(key, material);
    return material;
}

resource::AssetProxy<resource::Material> GetSkyMaterial(const FVec3 &color)
{
    return CreateMaterial(FVec3{0.0f, 0.0f, 0.0f}, color, 1.0f, 0.0f);
}
} // namespace dynamon::render
