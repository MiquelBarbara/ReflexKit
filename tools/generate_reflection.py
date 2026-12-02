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

    for index, line in enumerate(lines):
        marker = line.strip()

        if marker == "REFLECT_ENUM()":
            if index + 1 >= len(lines):
                raise ValueError(f"{source}:{index + 1}: falta la declaración del enum")
            enum_metadata.append(generate_enum(source, lines, index + 1))
        elif marker == "REFLECT_COMPONENT()":
            declaration = lines[index + 1].strip()
            component = declaration.split()[1]
            if component in components:
                raise ValueError(f"{source}:{index + 2}: componente duplicado: {component}")
            components[component] = []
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


def main():
    project = Path(__file__).resolve().parents[1] / "ReflexKit"
    parser = argparse.ArgumentParser(description="Generate C++ reflection descriptors.")
    parser.add_argument("sources", nargs="*", type=Path)
    parser.add_argument("--output", type=Path, default=project / "reflection.generated.h")
    args = parser.parse_args()
    sources = args.sources or [project / "examples" / name for name in ("Health.h", "Movement.h")]

    components = {}
    enum_metadata = []
    for source in sources:
        scan_source(source, components, enum_metadata)

    field_tables = []
    for name, declarations in components.items():
        field_tables.append("\n".join([
            f"constexpr Field<{name}> {name}Fields[] = {{",
            *declarations,
            "};",
            f"constexpr auto {name}FieldInfo = describeFields<{name}Fields>();",
        ]))

    registry = "\n".join([
        f"constexpr std::array<ComponentDescriptor, {len(components)}> componentDescriptors = {{{{",
        *(f'    {{"{name}", {name}FieldInfo}},' for name in components),
        "}};",
    ])
    includes = "\n".join(
        f'#include "{Path(relpath(source.resolve(), args.output.parent.resolve())).as_posix()}"'
        for source in sources
    )
    generated = "\n\n".join([includes, *enum_metadata, *field_tables, registry])
    args.output.write_text(generated + "\n", encoding="utf-8")

if __name__ == "__main__":
    main()
