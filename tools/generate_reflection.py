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
        elif marker == "REFLECT_FIELD()" and component is not None:
            declaration = lines[index + 1].strip()
            field = declaration.split("=", 1)[0].split()[-1]
            declarations.append(f'constexpr FloatField field{{"{field}", &{component}::{field}}};')

    output = source.with_name("reflection.generated.h")
    output.write_text("\n".join(declarations) + "\n", encoding="utf-8")

if __name__ == "__main__":
    main()
