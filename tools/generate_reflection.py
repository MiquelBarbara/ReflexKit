from pathlib import Path


def main():
    source = Path(__file__).resolve().parents[1] / "ReflexKit" / "main.cpp"
    lines = source.read_text(encoding="utf-8-sig").splitlines()
    component = None
    declarations = []

    for index, line in enumerate(lines):
        marker = line.strip()

        if marker == "REFLECT_COMPONENT()":
            declaration = lines[index + 1].strip()
            component = declaration.split()[1]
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

            declarations.append(
                f'    reflect<&{component}::{field}>("{field}", {range_value}),'
            )

    output = source.with_name("reflection.generated.h")
    generated = "constexpr Field fields[] = {\n" + "\n".join(declarations) + "\n};\n"
    output.write_text(generated, encoding="utf-8")

if __name__ == "__main__":
    main()
