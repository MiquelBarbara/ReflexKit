import argparse
import re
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


def scan_source(source, components, enum_metadata):
    lines = source.read_text(encoding="utf-8-sig").splitlines()
    component = None
    reflected = False

    for index, line in enumerate(lines):
        marker = line.strip()

        if marker == "REFLECT_ENUM()":
            if index + 1 >= len(lines):
                raise ValueError(f"{source}:{index + 1}: falta la declaración del enum")
            enum_metadata.append(generate_enum(source, lines, index + 1))
            reflected = True
        elif marker == "REFLECT_COMPONENT()":
            declaration = lines[index + 1].strip()
            component = declaration.split()[1]
            if component in components:
                raise ValueError(f"{source}:{index + 2}: componente duplicado: {component}")
            components[component] = []
            reflected = True
        elif (
            component is not None
            and marker.startswith("REFLECT_FIELD(")
            and marker.endswith(")")
        ):
            declaration = lines[index + 1].strip()
            field = declaration.split("=", 1)[0].split()[-1]
            options = marker[len("REFLECT_FIELD("):-1].strip()
            range_value = "std::nullopt"

            if options:
                if not options.startswith("Range(") or not options.endswith(")"):
                    raise ValueError(f"Opción desconocida en {field}: {options}")

                minimum, maximum = options[len("Range("):-1].split(",")
                range_value = f"FloatRange{{{minimum.strip()}, {maximum.strip()}}}"

            components[component].append(
                f'    reflect<{component}, &{component}::{field}>("{field}", {range_value}),'
            )

    return reflected


def include_header(source, output_dir):
    return f'#include "{Path(relpath(source, output_dir)).as_posix()}"'


def generate_module(sources, register, registry_header, output_dir):
    components = {}
    enum_metadata = []
    reflected_headers = [
        source for source in sources
        if scan_source(source, components, enum_metadata)
    ]

    field_tables = []
    for name, declarations in components.items():
        field_tables.append("\n".join([
            f"constexpr std::array<Field<{name}>, {len(declarations)}> {name}Fields = {{{{",
            *declarations,
            "}};",
            f"constexpr auto {name}FieldInfo = describeFields<{name}Fields>();",
        ]))

    registry = "\n".join([
        f"constexpr std::array<ComponentDescriptor, {len(components)}> componentDescriptors = {{{{",
        *(f'    {{"{name}", {name}FieldInfo}},' for name in components),
        "}};",
    ])
    includes = "\n".join(
        include_header(source, output_dir) for source in [registry_header, *reflected_headers]
    )
    module_access = "\n".join([
        f"void {register}(ReflectionRegistry& registry)",
        "{",
        "    registry.registerComponents(componentDescriptors);",
        "}",
    ])
    return "\n\n".join([includes, *enum_metadata, *field_tables, registry, module_access]) + "\n"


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


def main():
    parser = argparse.ArgumentParser(description="Generate C++ reflection for built-in modules.")
    parser.add_argument("--modules", required=True, type=Path)
    parser.add_argument("--headers", required=True, type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    args = parser.parse_args()

    modules_root = args.modules.resolve()
    output_dir = args.output_dir.resolve()
    modules = {}
    for line in args.headers.read_text(encoding="utf-8-sig").splitlines():
        if not line.strip():
            continue
        source = Path(line).resolve()
        module = source.relative_to(modules_root).parts[0]
        modules.setdefault(module, []).append(source)

    registry_header = modules_root.parent / "ReflectionRegistry.h"
    registrations = []
    outputs = {}
    for module, headers in sorted(modules.items()):
        register = "registerModule_" + re.sub(r"[^A-Za-z0-9]+", "_", module)
        if register in registrations:
            raise ValueError(f"Nombre de módulo ambiguo: {module}")
        registrations.append(register)
        outputs[f"{module}.reflection.generated.cpp"] = generate_module(
            sorted(headers), register, registry_header, output_dir
        )

    outputs["RegisterBuiltInReflection.generated.cpp"] = generate_bootstrap(
        registrations, modules_root.parent / "BuiltInReflection.h", output_dir
    )
    output_dir.mkdir(parents=True, exist_ok=True)
    for name, source in outputs.items():
        output = output_dir / name
        if not output.exists() or output.read_text(encoding="utf-8") != source:
            output.write_text(source, encoding="utf-8")
    (output_dir / "reflection.stamp").touch()

if __name__ == "__main__":
    main()
