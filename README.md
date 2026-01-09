# Songbird

<p align="center">
  <img src="Sunbird-Agent.png" alt="Songbird Agent" width="400"/>
</p>

<p align="center">
  <strong>v1.0.0</strong>
</p>

Inspired by the Songbird from Cyberpunk 2077 - an intelligent construct that assists with complex tasks. This CLI agent brings that concept to your development workflow, automating tasks using local LLMs via Ollama and bla-bla-bla (HOLY FUCK I JUST LOVE THIS CHARACTER). Sorry, im bad in C++, shitty work for now.

## Features

- Integration with Ollama for local LLM inference
- Project context awareness (scans codebase structure, symbols, imports)
- Git operations (status, diff, commit, push, pull)
- Task processing from file (batch automation)
- Interactive chat with code context
- AI-assisted file editing and generation
- Python-based deep code analysis (AST parsing)

## Requirements

- C++17 compiler (GCC 8+ or Clang 7+)
- CMake 3.16+
- libcurl
- Ollama running locally
- Python 3.8+ (for context analyzer)

## Building

### Using Make (recommended)

```bash
make
```

### Using CMake

```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
```

## Installation

```bash
sudo make install
```

Or run directly from the build directory:

```bash
./build/songbird
```

## Building Releases

### Linux Release

```bash
make release
# Output: release/songbird-linux-x86_64 (~600KB)
```

### Windows Release (cross-compile from Linux)

1. Install mingw-w64 toolchain:
```bash
sudo apt install mingw-w64 mingw-w64-tools
```

2. Download Windows curl library:
```bash
mkdir -p deps/win && cd deps/win
curl -LO https://curl.se/windows/dl-8.11.1_1/curl-8.11.1_1-win64-mingw.zip
unzip curl-8.11.1_1-win64-mingw.zip
rm curl-8.11.1_1-win64-mingw.zip
cd ../..
```

3. Build:
```bash
make release-win
# Output: release/songbird-windows-x86_64.exe (~5MB)
```

## Usage

### Interactive Mode

```bash
songbird [project_path]
```

### With Pre-selected Model

```bash
songbird -m llama3.2
```

### Batch Task Processing

```bash
songbird -m codellama -t tasks.txt
```

## Commands

| Command | Aliases | Description |
|---------|---------|-------------|
| `help` | `h`, `?` | Show available commands |
| `models` | `list-models`, `lm` | List available Ollama models |
| `model` | `use`, `m` | Select model to use |
| `chat` | `c`, `ask` | Chat with the model |
| `clear-chat` | `cc` | Clear chat history |
| `scan` | `refresh`, `index` | Scan project for context |
| `context` | `ctx` | Show current context |
| `structure` | `tree`, `ls` | Show project structure |
| `status` | `gs` | Show git status |
| `diff` | `gd` | Show git diff |
| `commit` | `gc` | Commit changes (AI-generated message) |
| `push` | `gp` | Push to remote |
| `pull` | `gl` | Pull from remote |
| `tasks` | `t` | Load and show tasks from file |
| `run-tasks` | `rt`, `process` | Process tasks from file |
| `read` | `cat`, `show` | Read and show file content |
| `edit` | `e` | Edit file with AI assistance |
| `generate` | `gen`, `create` | Generate new file with AI |
| `config` | `cfg` | Show/set configuration |
| `dir` | `cd`, `chdir` | Change working directory |
| `analyze` | `py-analyze` | Run Python context analyzer |

## Task File Format

Tasks can be defined in plain text or JSON format.

### Plain Text Format (tasks.txt)

```
# Comments start with #
1. Create a new utility function for string parsing file:src/utils.cpp
2. Fix the bug in authentication module
3. Add unit tests for the parser
4. Commit all changes
5. Push to remote
```

### JSON Format (tasks.json)

```json
[
  {
    "id": 1,
    "description": "Create utility function",
    "type": "code_write",
    "target_file": "src/utils.cpp",
    "details": "Function should parse CSV strings"
  },
  {
    "id": 2,
    "description": "Commit changes",
    "type": "git_commit"
  }
]
```

### Task Types

- `code_write` - Create new code/file
- `code_edit` - Modify existing code
- `code_review` - Review code
- `git_commit` - Commit changes
- `git_push` - Push to remote
- `run_command` - Execute shell command
- `custom` - General task

## Configuration

```bash
# Enable auto-commit after each task
config auto-commit on

# Enable auto-push after all tasks complete
config auto-push on

# Toggle streaming output
config streaming off
```

## Context System

Songbird maintains project context to provide relevant information to the LLM:

1. **Project structure** - Directory layout, file list
2. **Language detection** - Identifies programming languages used
3. **Symbol extraction** - Classes, functions, variables
4. **Import analysis** - Dependencies and relationships
5. **Config files** - CMakeLists.txt, package.json, Cargo.toml, etc.

Context is cached in `.songbird_cache.json` for faster startup.

## Python Analyzer

For deeper code analysis, use the Python analyzer:

```bash
# Analyze single file
python3 scripts/context_analyzer.py analyze src/main.cpp

# Analyze entire project
python3 scripts/context_analyzer.py project .

# Generate context prompt (work 50/50 eheh)
python3 scripts/context_analyzer.py context .
```

## Example Workflow

```bash
# Start in project directory
cd my-project
songbird

# Select model
> model codellama:13b

# Scan project
> scan

# Chat about the codebase
> chat How does the authentication system work?

# Edit a file
> edit src/auth.cpp Add rate limiting to the login function

# Generate new file
> generate src/ratelimit.hpp Rate limiter class with token bucket algorithm

# Commit changes
> commit

# Push to remote (really work 0_0)
> push
```

## License

MIT
