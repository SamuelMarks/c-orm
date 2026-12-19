"""Enforces enum return types in C files using libclang.

This script acts as a pre-commit hook that parses C source code and
verifies that functions (with the exception of mathematical functions)
return an enum or a typedef resolving to an enum.
"""

import sys
import os
import argparse
import fnmatch
from pathlib import Path
import clang.cindex
from clang.cindex import (
    CursorKind,
    TypeKind,
    CompilationDatabase,
    CompilationDatabaseError,
)

DEFAULT_SYMBOL_EXCEPTIONS = ["EM_JS"]
"""list: List of symbols that, if present in a function, exempt it from the return type check."""


def is_test_function(name: str) -> bool:
    """Checks if a function is a test function to be ignored by default.

    Args:
        name (str): The name of the function to check.

    Returns:
        bool: True if it's a test function, False otherwise.
    """
    if not name:
        return False
    return name == "main" or name.lower().startswith("test_") or name.startswith("TEST")


def is_math_function(name: str) -> bool:
    """Checks if a function name typically implies mathematical operations.

    Args:
        name (str): The name of the function to check.

    Returns:
        bool: True if the function is mathematically oriented, False otherwise.
    """
    if not name:
        return False
    name_lower = name.lower()
    # Basic heuristic for arithmetic/math/calculating functions
    if (
        name_lower.startswith("compare_")
        or "cmp" in name_lower
        or name_lower.startswith("sort_")
    ):
        return True
    math_keywords = [
        "add",
        "sub",
        "mul",
        "div",
        "calc",
        "math",
        "compute",
        "sum",
        "pow",
        "sqrt",
        "abs",
    ]
    return any(kw in name_lower for kw in math_keywords)


def is_foreign_abi_callback(name: str) -> bool:
    """Checks if a function pointer represents an external OS/C-library dlsym ABI symbol.

    Args:
        name (str): The identifier name of the typedef, field, or variable.

    Returns:
        bool: True if it is a foreign ABI symbol loaded via dlsym/GetProcAddress.
    """
    if not name:
        return False
    foreign_prefixes = (
        "dyn_",
        "PQ",
        "mysql_",
        "sqlite3_",
        "SQL",
        "LoadLibrary",
        "GetProcAddress",
        "GetModuleHandle",
        "SetErrorMode",
        "FreeLibrary",
        "LocalFree",
        "FARPROC_t",
        "QueryPerformanceCounter",
        "QueryPerformanceFrequency",
        "CryptProtectData",
        "CryptUnprotectData",
        "RtlGenRandom",
        "SystemFunction036",
        "BCryptGenRandom",
        "InitializeCriticalSection",
        "EnterCriticalSection",
        "LeaveCriticalSection",
        "DeleteCriticalSection",
        "Sleep",
    )
    return name.startswith(foreign_prefixes)


def unwrap_function_pointer_proto(clang_type):
    """Unwraps a clang Type if it is a pointer to a function prototype.

    Args:
        clang_type: libclang Type instance.

    Returns:
        Canonical function prototype Type, or None if not a function pointer.
    """
    canon = clang_type.get_canonical()
    if canon.kind == TypeKind.POINTER:
        pointee = canon.get_pointee().get_canonical()
        if pointee.kind in (TypeKind.FUNCTIONPROTO, TypeKind.FUNCTIONNOPROTO):
            return pointee
    return None


def should_exclude(
    filepath: str, exclude_patterns: list, use_default_exceptions: bool
) -> bool:
    """Checks if a file should be excluded based on patterns or default rules.

    Args:
        filepath (str): The path to the file to check.
        exclude_patterns (list): A list of glob patterns to exclude.
        use_default_exceptions (bool): Whether to apply default test file exclusions.

    Returns:
        bool: True if the file should be excluded, False otherwise.
    """
    path = Path(filepath)
    if any(part.startswith("build") or part == ".git" for part in path.parts):
        return True
    for pattern in exclude_patterns:
        if fnmatch.fnmatch(filepath, pattern) or fnmatch.fnmatch(path.name, pattern):
            return True

    if use_default_exceptions:
        if fnmatch.fnmatch(path.name, "test_*.c") or fnmatch.fnmatch(
            path.name, "test_*.h"
        ):
            return True
        if "test" in path.parts or "tests" in path.parts or "_deps" in path.parts:
            return True
    return False


def gather_files(
    paths: list, exclude_patterns: list = None, use_default_exceptions: bool = True
) -> list:
    """Gathers C source and header files from a list of files and directories.

    Args:
        paths (list): A list of file or directory paths to search.
        exclude_patterns (list, optional): A list of glob patterns for files to exclude.
        use_default_exceptions (bool, optional): Whether to exclude test files by default.

    Returns:
        list: A sorted list of unique C/header file paths.
    """
    if exclude_patterns is None:
        exclude_patterns = []

    c_files = []
    for path_str in paths:
        path = Path(path_str)
        if path.is_file():
            c_files.append(str(path))
        elif path.is_dir():
            c_files.extend(str(p) for p in path.rglob("*.c"))
            c_files.extend(str(p) for p in path.rglob("*.h"))

    filtered_files = [
        f
        for f in c_files
        if not should_exclude(f, exclude_patterns, use_default_exceptions)
    ]
    return sorted(list(set(filtered_files)))


def check_file(
    filename: str,
    compile_args: list,
    print_errors: bool = True,
    comp_db=None,
    use_default_exceptions: bool = True,
    use_default_symbol_exceptions: bool = True,
) -> int:
    """Parses a C file and checks for invalid return types on its functions.

    Args:
        filename (str): The path to the C source file to verify.
        compile_args (list): A list of compilation arguments for libclang.
        print_errors (bool): Whether to print individual function errors.
        comp_db: Optional clang CompilationDatabase for resolving include paths.
        use_default_exceptions (bool): Whether to skip test functions.
        use_default_symbol_exceptions (bool): Whether to skip functions containing default exception symbols.

    Returns:
        int: The number of violations found in the file (0 means passing).
    """
    index = clang.cindex.Index.create()

    args_to_use = compile_args
    if comp_db:
        cmds = comp_db.getCompileCommands(os.path.abspath(filename))
        if not cmds and filename.endswith(".h"):
            probe = os.path.abspath("src/c_orm_alloc.c")
            if os.path.isfile(probe):
                cmds = comp_db.getCompileCommands(probe)
        if cmds:
            for cmd in cmds:
                raw_args = list(cmd.arguments)[1:]
                cmd_file = cmd.filename
                # Filter out arguments that cause libclang to fail parsing (like output paths)
                filtered_args = []
                skip_next = False
                for arg in raw_args:
                    if skip_next:
                        skip_next = False
                        continue
                    if arg == "-o":
                        skip_next = True
                        continue
                    if (
                        arg == "-c"
                        or arg == os.path.abspath(filename)
                        or arg == filename
                        or arg == cmd_file
                        or arg == os.path.abspath(cmd_file)
                    ):
                        continue
                    filtered_args.append(arg)
                if filename.endswith(".h"):
                    hdr_args = ["-x", "c"]
                    i_arg = 0
                    while i_arg < len(filtered_args):
                        a = filtered_args[i_arg]
                        if a in ("-I", "-D", "-isystem", "-isysroot") and (
                            i_arg + 1 < len(filtered_args)
                        ):
                            hdr_args.extend([a, filtered_args[i_arg + 1]])
                            i_arg += 2
                            continue
                        if a.startswith(("-I", "-D", "-std=")):
                            hdr_args.append(a)
                        i_arg += 1
                    filtered_args = hdr_args
                args_to_use = filtered_args
                break

    args_to_use = list(args_to_use)
    if sys.platform == "darwin" and "-isysroot" not in args_to_use:
        import subprocess

        try:
            sdk_path = subprocess.check_output(
                ["xcrun", "--show-sdk-path"], text=True
            ).strip()
            if sdk_path and os.path.exists(sdk_path):
                args_to_use.extend(["-isysroot", sdk_path])
        except Exception:
            pass
    if not any("-I" in a and "include" in a for a in args_to_use):
        if os.path.isdir("include"):
            args_to_use.append("-Iinclude")
        elif os.path.isdir("../include"):
            args_to_use.append("-I../include")
    for dep_dir in [
        "../c-str-span/c_str_span",
        "../c89stringutils/c89stringutils",
        "../c-fs/include",
        "../greatest",
        "build/_deps/greatest-src",
        "build/_deps/cdd_c-src/include",
        "build/_deps/cdd_c-src/src",
        "build/_deps/cdd_c-build/src",
        "build/_deps/c_str_span-src/c_str_span",
        "build/_deps/c_str_span-build",
        "build/_deps/c_str_span-build/c_str_span",
        "build/_deps/c89stringutils-src/c89stringutils",
        "build/_deps/c89stringutils-build",
        "build/_deps/cfs-src/include",
        "build/_deps/parson-src",
    ]:
        if os.path.isdir(dep_dir) and not any(dep_dir in a for a in args_to_use):
            args_to_use.append(f"-I{dep_dir}")

    try:
        tu = index.parse(filename, args=args_to_use)
    except Exception as e:
        if print_errors:
            print(f"Error parsing {filename}: {e}", file=sys.stderr)
        return 1

    file_lines = []
    if use_default_symbol_exceptions:
        try:
            with open(filename, "r", encoding="utf-8", errors="ignore") as f:
                file_lines = f.readlines()
        except Exception:
            pass

    errors = 0
    # Walk the AST
    for cursor in tu.cursor.walk_preorder():
        if cursor.kind == CursorKind.FUNCTION_DECL:
            # Check if this function is defined in the target file (ignore included headers)
            if cursor.location.file and os.path.abspath(
                cursor.location.file.name
            ) == os.path.abspath(filename):
                if use_default_symbol_exceptions and file_lines:
                    start_line = cursor.extent.start.line - 1
                    end_line = cursor.extent.end.line - 1
                    decl_line = cursor.location.line - 1

                    lines_to_check = []
                    if start_line >= 0 and end_line >= start_line:
                        lines_to_check = file_lines[start_line : end_line + 1]
                    if (
                        decl_line >= 0
                        and (decl_line < start_line or decl_line > end_line)
                        and decl_line < len(file_lines)
                    ):
                        lines_to_check.append(file_lines[decl_line])

                    func_text = "".join(lines_to_check)
                    if any(sym in func_text for sym in DEFAULT_SYMBOL_EXCEPTIONS):
                        continue

                ret_type = cursor.result_type

                # Resolve typedefs to their underlying type
                canon_type = ret_type.get_canonical()

                # Check if it's an enum
                if canon_type.kind == TypeKind.ENUM:
                    continue

                if (
                    is_foreign_abi_callback(cursor.spelling)
                    and not cursor.is_definition()
                ):
                    continue

                # Check for exception: arithmetic/math functions returning primitive numeric types
                if is_math_function(cursor.spelling):
                    if canon_type.kind in [
                        TypeKind.INT,
                        TypeKind.UINT,
                        TypeKind.LONG,
                        TypeKind.ULONG,
                        TypeKind.LONGLONG,
                        TypeKind.ULONGLONG,
                        TypeKind.FLOAT,
                        TypeKind.DOUBLE,
                        TypeKind.LONGDOUBLE,
                        TypeKind.SHORT,
                        TypeKind.USHORT,
                        TypeKind.CHAR_S,
                        TypeKind.SCHAR,
                        TypeKind.UCHAR,
                    ]:
                        continue

                # Check for exception: test functions
                if use_default_exceptions and is_test_function(cursor.spelling):
                    continue

                # If neither, it's a violation
                if print_errors:
                    print(
                        f"{filename}:{cursor.location.line}:{cursor.location.column}: "
                        f"error: Function '{cursor.spelling}' must return an enum or typedef to enum. Returned '{ret_type.spelling}' instead."
                    )
                errors += 1

        elif cursor.kind in (
            CursorKind.TYPEDEF_DECL,
            CursorKind.FIELD_DECL,
            CursorKind.VAR_DECL,
        ):
            if cursor.location.file and os.path.abspath(
                cursor.location.file.name
            ) == os.path.abspath(filename):
                decl_type = (
                    cursor.underlying_typedef_type
                    if cursor.kind == CursorKind.TYPEDEF_DECL
                    else cursor.type
                )
                fn_proto = unwrap_function_pointer_proto(decl_type)
                if fn_proto is None:
                    continue
                if is_foreign_abi_callback(cursor.spelling):
                    continue
                ret_type = fn_proto.get_result()
                canon_type = ret_type.get_canonical()
                if canon_type.kind == TypeKind.ENUM:
                    continue
                if is_math_function(cursor.spelling) and canon_type.kind in [
                    TypeKind.INT,
                    TypeKind.UINT,
                    TypeKind.LONG,
                    TypeKind.ULONG,
                    TypeKind.LONGLONG,
                    TypeKind.ULONGLONG,
                    TypeKind.FLOAT,
                    TypeKind.DOUBLE,
                    TypeKind.LONGDOUBLE,
                    TypeKind.SHORT,
                    TypeKind.USHORT,
                    TypeKind.CHAR_S,
                    TypeKind.SCHAR,
                    TypeKind.UCHAR,
                ]:
                    continue
                if use_default_exceptions and is_test_function(cursor.spelling):
                    continue
                if print_errors:
                    print(
                        f"{filename}:{cursor.location.line}:{cursor.location.column}: "
                        f"error: Function pointer '{cursor.spelling}' must return an enum or typedef to enum. Returned '{ret_type.spelling}' instead."
                    )
                errors += 1

    return errors


def main():
    """Executes the pre-commit hook logic, parsing arguments and checking files.

    Returns:
        None
    """
    parser = argparse.ArgumentParser(
        description="Enforce enum return types for C functions using libclang."
    )
    parser.add_argument(
        "paths",
        metavar="files_or_dirs",
        nargs="+",
        help="C files or directories to check",
    )
    parser.add_argument(
        "-p",
        "--build-dir",
        help="Path to build directory containing compile_commands.json",
    )
    parser.add_argument(
        "--libclang-path",
        help="Path to libclang shared object or directory containing it",
    )
    parser.add_argument(
        "--markdown-checklist",
        action="store_true",
        help="Output a markdown checklist of non-compliant files",
    )
    parser.add_argument(
        "--exclude-files",
        action="append",
        help="Glob pattern to exclude files (can be specified multiple times)",
    )
    parser.add_argument(
        "--no-default-exceptions",
        action="store_true",
        help="Disable default exceptions for test files and functions",
    )
    parser.add_argument(
        "--no-default-symbol-exceptions",
        action="store_true",
        help="Disable default symbol exceptions (e.g. EM_JS)",
    )
    parser.add_argument(
        "--",
        dest="compile_args",
        nargs=argparse.REMAINDER,
        help="Additional arguments for clang (e.g., -Iinclude)",
    )
    args = parser.parse_args()

    # Configure libclang path if provided or search common locations
    if args.libclang_path:
        if os.path.isdir(args.libclang_path):
            clang.cindex.Config.set_library_path(args.libclang_path)
        else:
            clang.cindex.Config.set_library_file(args.libclang_path)
    else:
        # Check if the default resolution works; if not, search common system paths
        try:
            _ = clang.cindex.Config().lib
        except (clang.cindex.LibclangError, Exception):
            import glob

            search_paths = [
                # macOS Homebrew & MacPorts
                "/opt/homebrew/opt/llvm/lib/libclang*.dylib",
                "/opt/homebrew/opt/llvm*/lib/libclang*.dylib",
                "/opt/homebrew/Cellar/llvm*/*/lib/libclang*.dylib",
                "/usr/local/opt/llvm*/lib/libclang*.dylib",
                "/opt/local/libexec/llvm-*/lib/libclang*.dylib",
                # macOS Xcode / CommandLineTools
                "/Library/Developer/CommandLineTools/usr/lib/libclang*.dylib",
                "/Applications/Xcode.app/Contents/Developer/Toolchains/XcodeDefault.xctoolchain/usr/lib/libclang*.dylib",
                # Linux common locations
                "/usr/lib/llvm-*/lib/libclang-[0-9]*.so*",
                "/usr/lib/llvm-*/lib/libclang.so*",
                "/usr/lib/x86_64-linux-gnu/libclang-[0-9]*.so*",
                "/usr/lib/aarch64-linux-gnu/libclang-[0-9]*.so*",
                "/usr/lib/x86_64-linux-gnu/libclang.so*",
                "/usr/lib/aarch64-linux-gnu/libclang.so*",
                "/usr/local/lib/libclang.so*",
                "/usr/lib/libclang.so*",
                # Windows
                "C:/Program Files/LLVM/bin/libclang.dll",
                "C:/Program Files (x86)/LLVM/bin/libclang.dll",
            ]

            candidates = []
            for pattern in search_paths:
                for match in glob.glob(pattern):
                    if match not in candidates:
                        candidates.append(match)

            try:
                if hasattr(clang, "__file__") and clang.__file__:
                    for match in glob.glob(
                        os.path.join(
                            os.path.dirname(clang.__file__), "native", "libclang*.*"
                        )
                    ):
                        if match not in candidates:
                            candidates.append(match)
            except Exception:
                pass

            resolved = False
            for match in candidates:
                if "libclang-cpp" in match or not os.path.isfile(match):
                    continue
                try:
                    clang.cindex.Config.set_library_file(match)
                    _ = clang.cindex.Config().lib
                    resolved = True
                    break
                except Exception:
                    continue

            if not resolved:
                for match in candidates:
                    if "libclang-cpp" in match or not os.path.isfile(match):
                        continue
                    try:
                        clang.cindex.Config.set_library_file(match)
                        clang.cindex.Config.set_compatibility_check(False)
                        _ = clang.cindex.Config().lib
                        resolved = True
                        break
                    except Exception:
                        continue

    compile_args = ["-x", "c"]
    if args.compile_args:
        # Strip the '--' if it's there
        compile_args.extend(
            args.compile_args[1:] if args.compile_args[0] == "--" else args.compile_args
        )

    comp_db = None
    if args.build_dir:
        try:
            comp_db = CompilationDatabase.fromDirectory(args.build_dir)
        except CompilationDatabaseError as e:
            print(
                f"Error: Could not load compilation database from '{args.build_dir}'.",
                file=sys.stderr,
            )
            print(f"Underlying error: {e}", file=sys.stderr)
            print(
                "\nTo fix this, you must generate a 'compile_commands.json' file in your build directory.",
                file=sys.stderr,
            )
            print(
                "If you are using CMake, configure your project with the following flag:",
                file=sys.stderr,
            )
            print(
                "    cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=ON <path_to_source>",
                file=sys.stderr,
            )
            sys.exit(1)

    files_to_check = gather_files(
        args.paths, args.exclude_files, not args.no_default_exceptions
    )

    total_errors = 0
    for filename in files_to_check:
        errors = check_file(
            filename,
            compile_args,
            print_errors=not args.markdown_checklist,
            comp_db=comp_db,
            use_default_exceptions=not args.no_default_exceptions,
            use_default_symbol_exceptions=not args.no_default_symbol_exceptions,
        )
        if errors > 0:
            if args.markdown_checklist:
                print(f"- [ ] {filename}")
            total_errors += errors

    if total_errors > 0:
        sys.exit(1)


if __name__ == "__main__":
    main()
