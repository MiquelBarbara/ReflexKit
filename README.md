# ReflexKit

ReflexKit is a C++20 reflection prototype for game-engine tools. Mark ordinary C++ types and fields with macros, then use generated descriptors to inspect and edit live objects at runtime. The included console inspector demonstrates the API with gameplay components and texture import settings.

```cpp
// ReflexKit/modules/Gameplay/CameraFollow.h
#pragma once

#include "../../Reflection.hpp"

REFLECT_TYPE()
struct CameraFollow
{
    REFLECT_FIELD(Range(0.0f, 20.0f), Label("Follow speed"))
    float speed = 5.0f;

    REFLECT_FIELD()
    bool enabled = true;
};
```

Add the header under `ReflexKit/modules/<Module>/` and build. MSBuild discovers new headers, including those in subfolders, and the Python generator creates the field descriptors and registry.

## Quick start

On Windows, install Visual Studio 2026 with **Desktop development with C++**, the MSVC **v145** toolset, and a Windows SDK. Install Python 3 and verify that `py -3 --version` works. The generator uses the Python standard library.

Open [ReflexKit.slnx](ReflexKit/ReflexKit.slnx), select **Debug | x64**, and press **Ctrl+F5**. To build and run from an x64 Visual Studio Developer PowerShell, run these commands from the repository root.

```powershell
msbuild ReflexKit\ReflexKit.vcxproj /t:Build /p:Configuration=Debug /p:Platform=x64
.\ReflexKit\x64\Debug\ReflexKit.exe
```

If you use a different Python installation, set `REFLEXKIT_PYTHON` to the full path of its executable before building or launching Visual Studio.

The demo edits a movement speed, toggles which texture settings are visible, and traverses an inherited field and a nested struct. It also shows how an invalid update leaves the original container or struct intact.

## Runtime API

Include the header for the type you want to edit. This example looks up the `speed` field by name and reports whether the write succeeded.

```cpp
#include "modules/Physics/Movement.h"

bool setMovementSpeed(Movement& movement, float speed)
{
    const auto registry = builtInReflection();
    const auto* type = registry.findType("Movement");
    if (type)
    {
        if (const auto* field = type->findField("speed"))
        {
            return field->write(InstanceRef::from(movement), Value::real(speed));
        }
    }
    return false;
}
```

Use `types()` to enumerate the registry. Descriptors are stored in a static table and remain valid until program teardown. An `InstanceRef` borrows the live object, which must outlive its use. A field read returns `std::nullopt` for an incompatible instance. A write returns `false` for an incompatible instance, a const instance, or an incompatible value.

## Supported declarations

| Feature | Example |
| --- | --- |
| `bool`, `int`, `unsigned int`, `float`, and `std::string` | [Health](ReflexKit/modules/Gameplay/Health.h) |
| Scoped enums marked with `REFLECT_ENUM()` | [Texture import settings](ReflexKit/modules/Assets/TextureImportSettings.h) |
| `std::vector<T>` and `std::map<std::string, T>` | [LOD settings](ReflexKit/modules/Rendering/LodSettings.h) |
| Reflected struct members and one public reflected base | [Area spawner](ReflexKit/modules/World/AreaSpawner.h) |

Place each annotation on its own line immediately above its declaration. The current generator expects type declarations at global scope, public fields with an `= value;` initializer, one enumerator per line, and a reflected base on the same line as the derived type declaration.

Container writes replace the contents only after all entries pass conversion. Element types must be initializable with `T{}`. Nested fields can be edited directly through `nestedObject`, or collectively with a partial `Value::Object` patch. Whole-object writes require copy construction and non-throwing move assignment. Inherited fields appear first and must have distinct names from fields on the derived type.

## Inspector metadata

Combine options inside `REFLECT_FIELD(...)` to describe labels, ranges, units, visibility, and more. Each option lives in its own header under [ReflexKit/metadata](ReflexKit/metadata). To add one, declare a type in `ReflectionMetadata` and mark it with `REFLECT_METADATA()`. Its name becomes the annotation name, and an optional `constexpr void validate() const` can validate its arguments at build time. See [Range.h](ReflexKit/metadata/Range.h).

Consumers query options with `field.metadata.get<Option>()`. The console inspector uses `ReadOnly` to block edits and `VisibleIf` to check a sibling enum field. `AssetFilter` and `Id` provide metadata for future asset selection and serialization.

## Repository layout

| Path | Purpose |
| --- | --- |
| [ReflexKit/Reflection.hpp](ReflexKit/Reflection.hpp) | Registry, descriptors, and typed field access |
| [ReflexKit/Value.h](ReflexKit/Value.h) | Values exchanged with reflected fields |
| [ReflexKit/modules](ReflexKit/modules) | Example components and settings |
| [ReflexKit/main.cpp](ReflexKit/main.cpp) | Console inspector and runnable examples |
| [tools/generate_reflection.py](tools/generate_reflection.py) | Build-time code generator |

The generated C++ lives under the MSBuild intermediate directory. The build regenerates it when inputs change or an output is missing.
