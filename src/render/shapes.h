#pragma once
#include "primitive/fvec3.h"
#include "resource/asset_proxy.h"
#include "resource/material.h"
#include "resource/mesh.h"

namespace dynamon::render
{
enum class Shape
{
    Box,
    Sphere,
    Cylinder,
    Cone,
    Dome,  // inside-out sphere for the sky
    Ring,  // flat torus lying on the XZ plane
    ThinRing,  // same with a thin tube, for large rings
    Count
};

// Builds every unit-sized shape mesh once; must run after the renderer is up.
void InitializeShapes();

// A unit shape: box/sphere/cylinder/cone span -0.5..0.5 on every axis.
[[nodiscard]]
resource::AssetProxy<resource::Mesh> GetShape(const Shape shape);

struct MaterialDesc
{
    FVec3 color{1.0f, 1.0f, 1.0f};
    Float emissive = 0.0f;  // multiplier on color
    Float roughness = 0.7f;
    Float metallic = 0.0f;
};

// Materials are cached by their quantized description.
[[nodiscard]]
resource::AssetProxy<resource::Material> GetMaterial(const MaterialDesc &desc);

// Sky material: only emissive, so lighting does not touch it.
[[nodiscard]]
resource::AssetProxy<resource::Material> GetSkyMaterial(const FVec3 &color);
} // namespace dynamon::render
