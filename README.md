# ReflexKit

ReflexKit is a C++20 reflection prototype for game-engine components and other editable data, such as texture import settings. A type is declared in normal C++ and annotated in its own header. The build generates the descriptors that the console Inspector uses to discover, display, read, and edit its fields.

## Build and run

The Visual Studio project targets the MSVC `v145` toolset and uses Python 3 for code generation. Open [ReflexKit.slnx](ReflexKit/ReflexKit.slnx), select **Debug | x64**, and press **Ctrl+F5**. The build uses `py -3` by default. To use a different interpreter, set `REFLEXKIT_PYTHON` to the full path of its executable before launching Visual Studio.

You can also build from a Visual Studio Developer PowerShell at the repository root.

```powershell
msbuild ReflexKit\ReflexKit.vcxproj /t:Build /p:Configuration=Debug /p:Platform=x64
.\ReflexKit\x64\Debug\ReflexKit.exe
```

The demo shows ranges, enum choices, and Inspector hints. It edits `Movement.speed` and `TextureImportSettings.filter` through their descriptors and demonstrates that a field rejects an instance of the wrong type.

## Reflect a type

Put a header under `ReflexKit/modules/<Module>/`. Subfolders within a module are discovered automatically. Mark the type and the fields to expose.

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

The prototype supports `bool`, `int`, `unsigned int`, `float`, `std::string`, `enum class` types marked with `REFLECT_ENUM()`, and reflected structs and classes. It also supports `std::vector<T>` and `std::map<std::string, T>` when `T` is a supported type. Keep annotations on their own lines, immediately above the corresponding declaration. The current generator expects public member fields written with `= value;` and one enumerator per line. [TextureImportSettings.h](ReflexKit/modules/Assets/TextureImportSettings.h) shows an enum and multiple options on one field.

Vectors are exposed as `Value::Array` and string-keyed maps as `Value::Object`. A write replaces the container after every element or entry has been converted successfully. [LodSettings.h](ReflexKit/modules/Rendering/LodSettings.h) provides examples of a vector and a map of vectors.

## Nested fields and inheritance

Give a struct or class `REFLECT_TYPE()` before using it as a reflected member. The member descriptor exposes its child type through `nestedType` and an `InstanceRef` to the actual child through `nestedObject`. An Inspector can use those to open a field such as `spawn.radius`. A whole-object write accepts a `Value::Object` patch and preserves unspecified fields. It commits only after every entry is valid. Whole-object writes require copy construction and non-throwing move assignment.

A reflected type can inherit fields from one public reflected base, including across modules. Declare the base on the same line as the derived type. Inherited fields appear before fields declared by the derived type, and field names must be unique within the resulting descriptor. [AreaSpawner.h](ReflexKit/modules/World/AreaSpawner.h) combines an inherited field with a reflected struct member.

## Add a metadata option

Each option has its own header under [ReflexKit/metadata](ReflexKit/metadata). Declare it in `ReflectionMetadata` with `REFLECT_METADATA()` immediately above the type. The type name becomes the annotation name. An optional `constexpr void validate() const` method can reject invalid arguments during compilation, as [Range.h](ReflexKit/metadata/Range.h) demonstrates.

For example, the existing [Suffix.h](ReflexKit/metadata/Suffix.h) declares `Suffix`, which can be used as `REFLECT_FIELD(Suffix("px"))`. Consumers include the metadata header and query the descriptor with `field.metadata.get<ReflectionMetadata::Suffix>()`. The query returns a pointer to the option or `nullptr` if the field omits it.

The generator discovers each option from its definition. The Inspector supplies the behavior for the options it uses. In the console demo, `ReadOnly()` blocks Inspector edits, and `VisibleIf("filter", "Anisotropic")` checks a sibling enum field. `AssetFilter` and `Id` provide metadata for a future asset picker and serializer.

## Generation and runtime access

1. [The Visual Studio project](ReflexKit/ReflexKit.vcxproj) discovers module headers recursively and metadata headers under `metadata/`. It passes the file lists to [the Python generator](tools/generate_reflection.py) before C++ compilation.
2. The generator writes one reflection `.cpp` per module, `ReflectionMetadata.generated.hpp` to validate option names, `ReflectedTypes.generated.hpp` to link descriptors across modules, and `RegisterBuiltInReflection.generated.cpp` to register the modules. These files live under `$(IntDir)\reflection` and are rebuilt when tracked inputs change or an output is missing.
3. At startup, `builtInReflection()` returns a read-only registry over a static descriptor table initialized on first use. Pointers from `findType()` and spans from `types()` remain valid after the local registry goes out of scope, until program teardown. Consumers call `findType(name)` or iterate over `types()` to obtain descriptors. The registry implementation and typed accessors live in [Reflection.hpp](ReflexKit/Reflection.hpp).
4. A field descriptor reads and writes [Value](ReflexKit/Value.h) objects using an `InstanceRef` borrowed from the actual object. The accessors accept compatible instances, including a reflected derived instance for an inherited field. `read()` returns `std::nullopt` for a mismatched instance, and `write()` returns `false` for a mismatched instance, a const instance, or an incompatible value.

For example, the following code edits a `Movement` instance using the registered field name.

```cpp
const auto registry = builtInReflection();

Movement movement{};
if (const auto* type = registry.findType("Movement"))
{
    const auto speed = std::ranges::find(type->fields, "speed", &FieldInfo::name);
    if (speed != type->fields.end())
    {
        speed->write(InstanceRef::from(movement), Value::real(8.0));
    }
}
```

See [main.cpp](ReflexKit/main.cpp) for the full console Inspector and runnable examples.
