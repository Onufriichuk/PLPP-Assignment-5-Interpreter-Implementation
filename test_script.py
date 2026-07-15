import math
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
BINARY = ROOT / ("interpreter.exe" if os.name == "nt" else "interpreter")


def compile_program() -> None:
    compiler = "g++"
    command = [
        compiler,
        "-std=c++17",
        "-Wall",
        "-Wextra",
        "-pedantic",
        str(ROOT / "interpreter.cpp"),
        "-o",
        str(BINARY),
    ]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        print("Compilation failed:")
        print(result.stdout)
        print(result.stderr)
        sys.exit(1)


def run_session(lines: list[str]) -> tuple[list[str], str]:
    process = subprocess.Popen(
        [str(BINARY)],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    input_data = "\n".join(lines + ["exit"]) + "\n"
    stdout, stderr = process.communicate(input_data)
    outputs = [line.strip() for line in stdout.splitlines() if line.strip()]
    return outputs, stderr.strip()


def assert_equal(name: str, actual: list[str], expected: list[str]) -> None:
    if actual != expected:
        raise AssertionError(
            f"{name} failed\nExpected: {expected}\nActual:   {actual}"
        )
    print(f"PASS: {name}")


def assert_close(name: str, actual_text: str, expected: float, tolerance: float = 1e-6) -> None:
    actual = float(actual_text)
    if not math.isclose(actual, expected, rel_tol=tolerance, abs_tol=tolerance):
        raise AssertionError(
            f"{name} failed\nExpected approximately: {expected}\nActual: {actual}"
        )
    print(f"PASS: {name}")


def main() -> None:
    compile_program()

    tests = [
        (
            "operator precedence",
            ["5 + 3 * 2"],
            ["11"],
        ),
        (
            "parentheses and unary minus",
            ["-(5 + 3) * 2"],
            ["-16"],
        ),
        (
            "built-in functions",
            ["pow(2, 4)", "abs(-7)", "max(5, 2)", "min(3, 4)"],
            ["16", "7", "5", "3"],
        ),
        (
            "nested expressions",
            ["max(min(3 * 2, 2), 2)"],
            ["2"],
        ),
        (
            "immutable variables",
            [
                "var a = max(min(3 * 2, 2), 2)",
                "a + 3",
                "var a = 100",
            ],
            ["5", "Error: Variable 'a' is immutable and cannot be redefined"],
        ),
        (
            "user-defined function",
            [
                "def myfunc(a, b) { min(a, b) + max(a, b) }",
                "myfunc(3, 4)",
            ],
            ["7"],
        ),
        (
            "function using global immutable variable",
            [
                "var offset = 10",
                "def addOffset(x) { x + offset }",
                "addOffset(5)",
            ],
            ["15"],
        ),
        (
            "division by zero",
            ["10 / 0"],
            ["Error: Division by zero"],
        ),
        (
            "wrong function argument count",
            ["pow(2)"],
            ["Error: pow expects 2 argument(s), got 1"],
        ),
    ]

    for name, input_lines, expected in tests:
        output, error = run_session(input_lines)
        if error:
            raise AssertionError(f"{name} produced stderr: {error}")
        assert_equal(name, output, expected)

    integral_output, error = run_session([
        "def line(x) { 2 * x }",
        "integral(line, 0, 3)",
    ])
    if error:
        raise AssertionError(f"integral test produced stderr: {error}")
    if len(integral_output) != 1:
        raise AssertionError(f"integral test returned unexpected output: {integral_output}")
    assert_close("higher-order integral", integral_output[0], 9.0)

    reverse_integral_output, error = run_session([
        "def square(x) { x * x }",
        "integral(square, 3, 0)",
    ])
    if error:
        raise AssertionError(f"reverse integral test produced stderr: {error}")
    assert_close("integral with reversed bounds", reverse_integral_output[0], -9.0)

    print("\nAll tests passed.")


if __name__ == "__main__":
    main()
