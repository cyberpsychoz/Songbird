#!/usr/bin/env python3
"""
Context Analyzer for Songbird Agent
Provides deep code analysis using AST parsing for better context understanding.
"""

import ast
import json
import sys
import os
import re
from pathlib import Path
from typing import Dict, List, Any, Optional
from dataclasses import dataclass, asdict
from collections import defaultdict


@dataclass
class FunctionInfo:
    name: str
    line: int
    args: List[str]
    returns: Optional[str]
    docstring: Optional[str]
    calls: List[str]
    complexity: int


@dataclass
class ClassInfo:
    name: str
    line: int
    bases: List[str]
    methods: List[FunctionInfo]
    attributes: List[str]
    docstring: Optional[str]


@dataclass
class ImportInfo:
    module: str
    names: List[str]
    alias: Optional[str]
    line: int


@dataclass
class FileAnalysis:
    path: str
    language: str
    imports: List[ImportInfo]
    classes: List[ClassInfo]
    functions: List[FunctionInfo]
    global_vars: List[str]
    todos: List[str]
    dependencies: List[str]


class PythonAnalyzer(ast.NodeVisitor):
    def __init__(self):
        self.imports: List[ImportInfo] = []
        self.classes: List[ClassInfo] = []
        self.functions: List[FunctionInfo] = []
        self.global_vars: List[str] = []
        self.current_class: Optional[ClassInfo] = None
        self.call_stack: List[str] = []

    def analyze(self, source: str) -> Dict[str, Any]:
        try:
            tree = ast.parse(source)
            self.visit(tree)
        except SyntaxError:
            pass
        return {
            "imports": [asdict(i) for i in self.imports],
            "classes": [asdict(c) for c in self.classes],
            "functions": [asdict(f) for f in self.functions],
            "global_vars": self.global_vars,
        }

    def visit_Import(self, node):
        for alias in node.names:
            self.imports.append(ImportInfo(
                module=alias.name,
                names=[],
                alias=alias.asname,
                line=node.lineno
            ))
        self.generic_visit(node)

    def visit_ImportFrom(self, node):
        names = [alias.name for alias in node.names]
        self.imports.append(ImportInfo(
            module=node.module or "",
            names=names,
            alias=None,
            line=node.lineno
        ))
        self.generic_visit(node)

    def visit_ClassDef(self, node):
        bases = [self._get_name(base) for base in node.bases]
        docstring = ast.get_docstring(node)

        class_info = ClassInfo(
            name=node.name,
            line=node.lineno,
            bases=bases,
            methods=[],
            attributes=[],
            docstring=docstring
        )

        old_class = self.current_class
        self.current_class = class_info

        for item in node.body:
            if isinstance(item, ast.FunctionDef) or isinstance(item, ast.AsyncFunctionDef):
                func_info = self._analyze_function(item)
                class_info.methods.append(func_info)
            elif isinstance(item, ast.Assign):
                for target in item.targets:
                    if isinstance(target, ast.Name):
                        class_info.attributes.append(target.id)

        self.classes.append(class_info)
        self.current_class = old_class

    def visit_FunctionDef(self, node):
        if self.current_class is None:
            func_info = self._analyze_function(node)
            self.functions.append(func_info)
        self.generic_visit(node)

    def visit_AsyncFunctionDef(self, node):
        self.visit_FunctionDef(node)

    def visit_Assign(self, node):
        if self.current_class is None:
            for target in node.targets:
                if isinstance(target, ast.Name):
                    self.global_vars.append(target.id)
        self.generic_visit(node)

    def _analyze_function(self, node) -> FunctionInfo:
        args = []
        for arg in node.args.args:
            args.append(arg.arg)

        returns = None
        if node.returns:
            returns = self._get_name(node.returns)

        docstring = ast.get_docstring(node)
        calls = self._get_calls(node)
        complexity = self._calculate_complexity(node)

        return FunctionInfo(
            name=node.name,
            line=node.lineno,
            args=args,
            returns=returns,
            docstring=docstring,
            calls=calls,
            complexity=complexity
        )

    def _get_calls(self, node) -> List[str]:
        calls = []
        for child in ast.walk(node):
            if isinstance(child, ast.Call):
                name = self._get_name(child.func)
                if name:
                    calls.append(name)
        return list(set(calls))

    def _calculate_complexity(self, node) -> int:
        complexity = 1
        for child in ast.walk(node):
            if isinstance(child, (ast.If, ast.While, ast.For, ast.ExceptHandler,
                                  ast.With, ast.Assert, ast.comprehension)):
                complexity += 1
            elif isinstance(child, ast.BoolOp):
                complexity += len(child.values) - 1
        return complexity

    def _get_name(self, node) -> str:
        if isinstance(node, ast.Name):
            return node.id
        elif isinstance(node, ast.Attribute):
            value = self._get_name(node.value)
            return f"{value}.{node.attr}" if value else node.attr
        elif isinstance(node, ast.Subscript):
            return self._get_name(node.value)
        elif isinstance(node, ast.Constant):
            return str(node.value)
        return ""


class CppAnalyzer:
    def __init__(self):
        self.classes: List[Dict] = []
        self.functions: List[Dict] = []
        self.includes: List[str] = []
        self.namespaces: List[str] = []

    def analyze(self, source: str) -> Dict[str, Any]:
        self._extract_includes(source)
        self._extract_classes(source)
        self._extract_functions(source)
        self._extract_namespaces(source)

        return {
            "includes": self.includes,
            "classes": self.classes,
            "functions": self.functions,
            "namespaces": self.namespaces,
        }

    def _extract_includes(self, source: str):
        pattern = r'#include\s*[<"]([^>"]+)[>"]'
        self.includes = re.findall(pattern, source)

    def _extract_classes(self, source: str):
        pattern = r'class\s+(\w+)(?:\s*:\s*(?:public|private|protected)\s+(\w+))?'
        for match in re.finditer(pattern, source):
            class_info = {
                "name": match.group(1),
                "base": match.group(2) if match.group(2) else None,
                "line": source[:match.start()].count('\n') + 1
            }
            self.classes.append(class_info)

    def _extract_functions(self, source: str):
        pattern = r'(?:(?:virtual|static|inline|constexpr|explicit)\s+)*(?:[\w:]+\s+)+(\w+)\s*\([^)]*\)\s*(?:const|override|final|noexcept)*\s*(?:->[\w\s:&*]+)?\s*[{;]'
        for match in re.finditer(pattern, source):
            if match.group(1) not in ['if', 'while', 'for', 'switch', 'catch']:
                func_info = {
                    "name": match.group(1),
                    "line": source[:match.start()].count('\n') + 1
                }
                self.functions.append(func_info)

    def _extract_namespaces(self, source: str):
        pattern = r'namespace\s+(\w+)'
        self.namespaces = list(set(re.findall(pattern, source)))


class JavaScriptAnalyzer:
    def __init__(self):
        self.imports: List[Dict] = []
        self.exports: List[str] = []
        self.functions: List[Dict] = []
        self.classes: List[Dict] = []

    def analyze(self, source: str) -> Dict[str, Any]:
        self._extract_imports(source)
        self._extract_exports(source)
        self._extract_functions(source)
        self._extract_classes(source)

        return {
            "imports": self.imports,
            "exports": self.exports,
            "functions": self.functions,
            "classes": self.classes,
        }

    def _extract_imports(self, source: str):
        pattern = r'import\s+(?:{([^}]+)}|(\w+))\s+from\s+[\'"]([^\'"]+)[\'"]'
        for match in re.finditer(pattern, source):
            self.imports.append({
                "names": match.group(1).split(',') if match.group(1) else [match.group(2)],
                "from": match.group(3),
                "line": source[:match.start()].count('\n') + 1
            })

    def _extract_exports(self, source: str):
        pattern = r'export\s+(?:default\s+)?(?:function|class|const|let|var)\s+(\w+)'
        self.exports = re.findall(pattern, source)

    def _extract_functions(self, source: str):
        patterns = [
            r'function\s+(\w+)\s*\([^)]*\)',
            r'const\s+(\w+)\s*=\s*(?:async\s*)?\([^)]*\)\s*=>',
            r'(\w+)\s*:\s*(?:async\s+)?function\s*\([^)]*\)',
        ]
        for pattern in patterns:
            for match in re.finditer(pattern, source):
                self.functions.append({
                    "name": match.group(1),
                    "line": source[:match.start()].count('\n') + 1
                })

    def _extract_classes(self, source: str):
        pattern = r'class\s+(\w+)(?:\s+extends\s+(\w+))?'
        for match in re.finditer(pattern, source):
            self.classes.append({
                "name": match.group(1),
                "extends": match.group(2),
                "line": source[:match.start()].count('\n') + 1
            })


def extract_todos(source: str) -> List[str]:
    todos = []
    patterns = [
        r'(?://|#)\s*TODO:?\s*(.+)$',
        r'(?://|#)\s*FIXME:?\s*(.+)$',
        r'(?://|#)\s*HACK:?\s*(.+)$',
        r'(?://|#)\s*XXX:?\s*(.+)$',
    ]
    for pattern in patterns:
        for match in re.finditer(pattern, source, re.MULTILINE):
            todos.append(match.group(1).strip())
    return todos


def analyze_file(path: str) -> Optional[FileAnalysis]:
    try:
        with open(path, 'r', encoding='utf-8', errors='ignore') as f:
            content = f.read()
    except Exception:
        return None

    ext = Path(path).suffix.lower()
    language_map = {
        '.py': 'python',
        '.pyi': 'python',
        '.js': 'javascript',
        '.jsx': 'javascript',
        '.ts': 'typescript',
        '.tsx': 'typescript',
        '.cpp': 'cpp',
        '.hpp': 'cpp',
        '.cc': 'cpp',
        '.cxx': 'cpp',
        '.c': 'c',
        '.h': 'c',
    }

    language = language_map.get(ext, 'unknown')
    analysis_result = {}

    if language == 'python':
        analyzer = PythonAnalyzer()
        analysis_result = analyzer.analyze(content)
    elif language in ('cpp', 'c'):
        analyzer = CppAnalyzer()
        analysis_result = analyzer.analyze(content)
    elif language in ('javascript', 'typescript'):
        analyzer = JavaScriptAnalyzer()
        analysis_result = analyzer.analyze(content)

    todos = extract_todos(content)

    imports = analysis_result.get('imports', [])
    if isinstance(imports, list) and imports and isinstance(imports[0], dict):
        import_infos = [ImportInfo(**i) if isinstance(i, dict) else i for i in imports]
    else:
        import_infos = []

    classes = analysis_result.get('classes', [])
    functions = analysis_result.get('functions', [])

    dependencies = []
    for imp in imports:
        if isinstance(imp, dict):
            mod = imp.get('module', '') or imp.get('from', '')
            if mod:
                dependencies.append(mod)

    return FileAnalysis(
        path=path,
        language=language,
        imports=import_infos,
        classes=classes,
        functions=functions,
        global_vars=analysis_result.get('global_vars', []),
        todos=todos,
        dependencies=list(set(dependencies))
    )


def analyze_project(root_path: str, extensions: List[str] = None) -> Dict[str, Any]:
    if extensions is None:
        extensions = ['.py', '.js', '.ts', '.jsx', '.tsx', '.cpp', '.hpp', '.c', '.h']

    ignored_dirs = {
        '.git', 'node_modules', '__pycache__', '.venv', 'venv',
        'build', 'dist', 'target', '.idea', '.vscode', 'vendor'
    }

    results = {
        "files": [],
        "summary": {
            "total_files": 0,
            "languages": defaultdict(int),
            "total_classes": 0,
            "total_functions": 0,
            "todos": [],
        }
    }

    root = Path(root_path)
    for path in root.rglob('*'):
        if any(ignored in path.parts for ignored in ignored_dirs):
            continue
        if path.suffix.lower() not in extensions:
            continue
        if not path.is_file():
            continue

        analysis = analyze_file(str(path))
        if analysis:
            file_dict = asdict(analysis)
            results["files"].append(file_dict)

            results["summary"]["total_files"] += 1
            results["summary"]["languages"][analysis.language] += 1
            results["summary"]["total_classes"] += len(analysis.classes)
            results["summary"]["total_functions"] += len(analysis.functions)
            results["summary"]["todos"].extend(analysis.todos)

    results["summary"]["languages"] = dict(results["summary"]["languages"])
    return results


def generate_context_prompt(analysis: Dict[str, Any], query: str = "") -> str:
    prompt_parts = []

    prompt_parts.append("=== PROJECT ANALYSIS ===")
    summary = analysis["summary"]
    prompt_parts.append(f"Total files: {summary['total_files']}")
    prompt_parts.append(f"Languages: {summary['languages']}")
    prompt_parts.append(f"Classes: {summary['total_classes']}")
    prompt_parts.append(f"Functions: {summary['total_functions']}")

    if summary['todos']:
        prompt_parts.append(f"\nTODOs found: {len(summary['todos'])}")
        for todo in summary['todos'][:10]:
            prompt_parts.append(f"  - {todo}")

    prompt_parts.append("\n=== FILE STRUCTURE ===")
    for file_info in analysis["files"]:
        prompt_parts.append(f"\n--- {file_info['path']} ({file_info['language']}) ---")

        if file_info['classes']:
            prompt_parts.append("Classes:")
            for cls in file_info['classes']:
                name = cls.get('name', 'Unknown')
                prompt_parts.append(f"  - {name}")

        if file_info['functions']:
            prompt_parts.append("Functions:")
            for func in file_info['functions'][:10]:
                name = func.get('name', 'Unknown')
                prompt_parts.append(f"  - {name}")

    return "\n".join(prompt_parts)


def main():
    if len(sys.argv) < 2:
        print("Usage: context_analyzer.py <command> [args]")
        print("Commands:")
        print("  analyze <path>       Analyze a single file")
        print("  project <path>       Analyze entire project")
        print("  context <path>       Generate context prompt")
        sys.exit(1)

    command = sys.argv[1]

    if command == "analyze" and len(sys.argv) >= 3:
        result = analyze_file(sys.argv[2])
        if result:
            print(json.dumps(asdict(result), indent=2, default=str))
        else:
            print(json.dumps({"error": "Failed to analyze file"}))

    elif command == "project" and len(sys.argv) >= 3:
        result = analyze_project(sys.argv[2])
        print(json.dumps(result, indent=2, default=str))

    elif command == "context" and len(sys.argv) >= 3:
        analysis = analyze_project(sys.argv[2])
        query = sys.argv[3] if len(sys.argv) > 3 else ""
        prompt = generate_context_prompt(analysis, query)
        print(prompt)

    else:
        print(f"Unknown command: {command}")
        sys.exit(1)


if __name__ == "__main__":
    main()
