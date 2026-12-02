import argparse
import re
from dataclasses import dataclass, field
from os.path import relpath
from pathlib import Path


def generate_enum(source, lines, declaration_index):
    declaration = lines[declaration_index].partition("//")[0].strip()
    signature, brace, remainder = declaration.partition("{")
    match = re.fullmatch(r"enum\s+class\s+([A-Za-z_]\w*)(?:\s*:\s*[^;{}]+)?", signature.strip())
    if not match or remainder.strip():
        raise ValueError(f"{source}:{declaration_index + 1}: se esperaba una declaración enum class")

    name = match[1]
    index = declaration_index + 1
    if not brace:
        if index >= len(lines) or lines[index].partition("//")[0].strip() != "{":
            raise ValueError(f"{source}:{index + 1}: se esperaba '{{' después de {name}")
        index += 1

    options = []
    for line_index in range(index, len(lines)):
        line = lines[line_index].partition("//")[0].strip()
        if not line:
            continue
        if line == "};":
            if not options:
                raise ValueError(f"{source}:{line_index + 1}: {name} debe declarar alguna opción")
            return "\n".join([
                f"template<> struct EnumMetadata<{name}> {{",
                "    static constexpr EnumOption options[] = {",
                *options,
                "    };",
                "};",
            ])

        match = re.fullmatch(r"([A-Za-z_]\w*)(?:\s*=\s*[^,{};]+)?\s*,?", line)
        if not match:
            raise ValueError(f"{source}:{line_index + 1}: se esperaba una opción de {name} por línea")
        option = match[1]
        options.append(f'        {{"{option}", enumNumber({name}::{option})}},')

    raise ValueError(f"{source}:{declaration_index + 1}: falta '}};' para cerrar {name}")


def discover_metadata(sources):
    metadata = {}
    for source in sources:
        lines = source.read_text(encoding="utf-8-sig").splitlines()
        for index, line in enumerate(lines):
            if line.strip() != "REFLECT_METADATA()":
                continue
            declaration = lines[index + 1].strip() if index + 1 < len(lines) else ""
            match = re.match(r"(?:struct|class)\s+([A-Za-z_]\w*)\b", declaration)
            if not match:
                raise ValueError(f"{source}:{index + 1}: se esperaba un tipo tras REFLECT_METADATA()")
            name = match[1]
            if name in metadata:
                raise ValueError(f"{source}:{index + 2}: metadato duplicado: {name}")
            metadata[name] = source
    return metadata


def generate_metadata_catalog(metadata):
    return "\n".join([
        "#pragma once",
        "",
        "#include <array>",
        "#include <string_view>",
        "",
        "namespace reflection_detail {",
        f"inline constexpr std::array<std::string_view, {len(metadata)}> metadataNames = {{{{",
        *(f'    "{name}",' for name in sorted(metadata)),
        "}};",
        "}",
        "",
    ])


@dataclass
class TypeDeclaration:
    kind: str
    public_bases: list[str]
    fields: list[tuple[str, str]] = field(default_factory=list)


def public_bases(kind, declaration):
    _, colon, bases = declaration.partition("{")[0].partition(":")
    if not colon:
        return []

    names = []
    default_access = "public" if kind == "struct" else "private"
    for base in bases.split(","):
        match = re.fullmatch(r"((?:(?:public|private|protected|virtual)\s+)*)([A-Za-z_]\w*)", base.strip())
        if match:
            access = next((token for token in match[1].split() if token != "virtual"), default_access)
            if access == "public":
                names.append(match[2])
    return names


def scan_source(source, types, enum_metadata):
    lines = source.read_text(encoding="utf-8-sig").splitlines()
    type_name = None
    reflected = False

    for index, line in enumerate(lines):
        marker = line.strip()

        if marker == "REFLECT_ENUM()":
            if index + 1 >= len(lines):
                raise ValueError(f"{source}:{index + 1}: falta la declaración del enum")
            enum_metadata.append(generate_enum(source, lines, index + 1))
            reflected = True
        elif marker == "REFLECT_TYPE()":
            declaration = lines[index + 1].partition("//")[0].strip() if index + 1 < len(lines) else ""
            match = re.match(r"(struct|class)\s+([A-Za-z_]\w*)\b", declaration)
            if not match:
                raise ValueError(f"{source}:{index + 1}: se esperaba un struct o class tras REFLECT_TYPE()")
            kind, type_name = match.groups()
            if type_name in types:
                raise ValueError(f"{source}:{index + 2}: tipo reflejado duplicado: {type_name}")
            types[type_name] = TypeDeclaration(kind, public_bases(kind, declaration[match.end():]))
            reflected = True
        elif (
            type_name is not None
            and marker.startswith("REFLECT_FIELD(")
            and marker.endswith(")")
        ):
            declaration = lines[index + 1].strip()
            field = declaration.split("=", 1)[0].split()[-1]
            options = marker[len("REFLECT_FIELD("):-1].strip()

            types[type_name].fields.append((field, options))

    return reflected


def include_header(source, output_dir):
    return f'#include "{Path(relpath(source, output_dir)).as_posix()}"'


def scan_module(sources):
    types = {}
    enum_metadata = []
    reflected_headers = [
        source for source in sources
        if scan_source(source, types, enum_metadata)
    ]
    return types, enum_metadata, reflected_headers


def generate_type_catalog(types):
    declarations = [f"{type_info.kind} {name};" for name, type_info in types.items()]
    entries = []
    for name, type_info in types.items():
        bases = [base for base in type_info.public_bases if base in types]
        if len(bases) > 1:
            raise ValueError(f"{name} tiene más de una base pública reflejada")
        entries.append("\n".join([
            f"template<> struct ReflectedType<{name}> {{",
            f"    using Base = {bases[0] if bases else 'void'};",
            "    static const TypeDescriptor& descriptor();",
            "};",
        ]))
    return "\n\n".join(["#pragma once", "\n".join(declarations), *entries]) + "\n"


def generate_module(module, register, reflection_header, metadata_headers, output_dir):
    types, enum_metadata, reflected_headers = module

    field_tables = []
    for name, type_info in types.items():
        metadata_values = []
        declarations = []
        for field, options in type_info.fields:
            metadata = "FieldMetadata{}"
            if options:
                storage = f"{name}Metadata_{len(metadata_values)}"
                metadata_values.append(f"constexpr auto {storage} = makeMetadataValues({options});")
                metadata = f"FieldMetadata::from<{storage}>()"
            declarations.append(f'    reflect<{name}, &{name}::{field}>("{field}", {metadata}),')
        field_tables.append("\n".join([
            *metadata_values,
            f"constexpr std::array<Field<{name}>, {len(declarations)}> {name}Fields = {{{{",
            *declarations,
            "}};",
            f"constexpr auto {name}FieldInfo = describeFields<{name}Fields>();",
            f"const TypeDescriptor& ReflectedType<{name}>::descriptor()",
            "{",
            f'    static const auto type = describeType<{name}, {name}FieldInfo>("{name}");',
            "    return type;",
            "}",
        ]))

    includes = "\n".join(
        include_header(source, output_dir) for source in [reflection_header, *metadata_headers, *reflected_headers]
    )
    module_access = "\n".join([
        f"void {register}(ReflectionRegistry& registry)",
        "{",
        f"    const std::array<TypeDescriptor, {len(types)}> typeDescriptors = {{{{",
        *(f"        ReflectedType<{name}>::descriptor()," for name in types),
        "    }};",
        "    registry.registerTypes(typeDescriptors);",
        "}",
    ])
    metadata_namespace = ["using namespace ReflectionMetadata;"] if metadata_headers else []
    return "\n\n".join([
        includes, *metadata_namespace, *enum_metadata, *field_tables, module_access,
    ]) + "\n"


def generate_bootstrap(registrations, header, output_dir):
    return "\n".join([
        include_header(header, output_dir),
        "",
        *(f"void {register}(ReflectionRegistry& registry);" for register in registrations),
        "",
        "void registerBuiltInReflection(ReflectionRegistry& registry)",
        "{",
        *(f"    {register}(registry);" for register in registrations),
        "}",
        "",
    ])


def read_header_manifest(path):
    return [Path(line).resolve() for line in path.read_text(encoding="utf-8-sig").splitlines() if line.strip()]


def main():
    parser = argparse.ArgumentParser(description="Generate C++ reflection for built-in modules.")
    parser.add_argument("--modules", required=True, type=Path)
    parser.add_argument("--headers", required=True, type=Path)
    parser.add_argument("--metadata-headers", required=True, type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    args = parser.parse_args()

    modules_root = args.modules.resolve()
    output_dir = args.output_dir.resolve()
    modules = {}
    for source in read_header_manifest(args.headers):
        module = source.relative_to(modules_root).parts[0]
        modules.setdefault(module, []).append(source)

    reflection_header = modules_root.parent / "Reflection.hpp"
    metadata = discover_metadata(read_header_manifest(args.metadata_headers))
    metadata_headers = sorted(set(metadata.values()))
    registrations = []
    outputs = {"ReflectionMetadata.generated.hpp": generate_metadata_catalog(metadata)}
    all_types = {}
    for module, headers in sorted(modules.items()):
        module_data = scan_module(sorted(headers))
        module_types, _, _ = module_data
        for name, type_info in module_types.items():
            if name in all_types:
                raise ValueError(f"Tipo reflejado duplicado entre módulos: {name}")
            all_types[name] = type_info
        register = "registerModule_" + re.sub(r"[^A-Za-z0-9]+", "_", module)
        if register in registrations:
            raise ValueError(f"Nombre de módulo ambiguo: {module}")
        registrations.append(register)
        outputs[f"{module}.reflection.generated.cpp"] = generate_module(
            module_data, register, reflection_header, metadata_headers, output_dir
        )

    outputs["ReflectedTypes.generated.hpp"] = generate_type_catalog(all_types)
    outputs["RegisterBuiltInReflection.generated.cpp"] = generate_bootstrap(
        registrations, reflection_header, output_dir
    )
    output_dir.mkdir(parents=True, exist_ok=True)
    for name, source in outputs.items():
        output = output_dir / name
        if not output.exists() or output.read_text(encoding="utf-8") != source:
            output.write_text(source, encoding="utf-8")
    (output_dir / "reflection.stamp").touch()

if __name__ == "__main__":
    main()
