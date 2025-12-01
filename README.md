# Minishell - Complete Workflow Documentation

A custom shell implementation in C that mimics bash behavior, built as a 42 school project.

## Table of Contents
1. [Project Overview](#project-overview)
2. [Architecture](#architecture)
3. [Workflow](#workflow)
4. [Key Components](#key-components)
5. [Evaluation Guide](#evaluation-guide)

---

## Project Overview

Minishell is a simplified bash-like shell that handles:
- **Command execution** (built-ins and external programs)
- **Pipelines** (`|`)
- **Redirections** (`<`, `>`, `>>`, `<<`)
- **Environment variables** and expansion
- **Signal handling** (Ctrl+C, Ctrl+D, Ctrl+\)
- **Quote parsing** (single and double quotes)
- **Memory management** via custom garbage collector

---

## Architecture

```
minishell/
├── main/                    # Entry point and main loop
├── src/
│   ├── parsing/            # Lexing and parsing
│   │   ├── lexing/         # Tokenization
│   │   └── command/        # Token to command conversion
│   └── execution/          # Command execution
│       └── executor_part/  # Built-ins, pipelines, redirections
├── Garbage_Collector/      # Memory management system
└── include/                # Headers and libft
```

---

## Workflow

### 1. **Initialization** (`main/main.c`)

```c
int main(int argc, char **argv, char **envp)
```

**What happens:**
- Initialize garbage collector via `gc_init()`
- Set up environment variables from `envp` using `init_environment()`
- Increment `SHLVL` to track shell depth
- Configure signal handlers with `set_signals_parent()`
- Enter main loop

**Why it matters:** This sets up the foundation - memory management, environment, and signal handling must work before processing commands.

---

### 2. **Main Loop** (`main/main_loop.c`)

```c
int main_loop(t_env_list *env, t_shell_state *shell)
```

**The cycle:**
```
Display prompt → Read input → Process → Execute → Repeat
```

**Interactive mode:**
- Uses `readline()` for input with history
- Displays prompt: `minishell$ `
- Handles EOF (Ctrl+D) gracefully

**Non-interactive mode:**
- Reads from stdin line by line
- No prompt displayed
- For piping commands: `echo "ls" | ./minishell`

---

### 3. **Input Processing** (`main/input_processing.c`)

#### Stage 1: Lexical Analysis (Tokenization)

**File:** `src/parsing/lexing/tokenize.c`

**Input:** `echo "hello world" > file.txt`

**Process:**
```c
int tokenize(t_token_list *lst, char *input, t_shell_state *shell)
```

Breaks input into tokens:
```
TK_WORD:     "echo"
TK_WORD:     "hello world"  (quotes removed but stored in segments)
TK_OUTFILE:  ">"
TK_WORD:     "file.txt"
```

**Key functions:**
- `handle_word()` - Regular words
- `handle_quoted_word()` - Quoted strings
- `handle_redir_token()` - Redirection operators
- `handle_pipe_token()` - Pipe operator

**Quote handling:**
- Single quotes: No expansion (`'$USER'` stays literal)
- Double quotes: Variable expansion (`"$USER"` expands to username)
- Stored as segments with type (`SEG_SING`, `SEG_DOU`, `SEG_NO`)

---

#### Stage 2: Syntax Validation

**File:** `src/parsing/lexing/token_check.c`

**Checks:**
- Pipes at start/end: `| ls` ❌
- Multiple pipes: `ls || cat` ❌
- Redirections without filename: `ls >` ❌
- Unmatched quotes: `echo "hello` ❌

```c
int validate_pipe_syntax(t_token_list *toklst)
```

---

#### Stage 3: Variable Expansion

**File:** `src/parsing/command/expand_env.c`

**Input:** `echo $USER works in $PWD`

**Process:**
```c
char *expand_or_not(t_expand_ctx *ctx, int last_status, t_shell_state *shell)
```

**Expansion rules:**
- `$VAR` → Environment variable value
- `$?` → Last exit status
- `$$` → Process ID
- In single quotes: No expansion
- In double quotes: Expand variables

**Example:**
```bash
$ USER=john
$ echo '$USER'    # Output: $USER
$ echo "$USER"    # Output: john
$ echo $USER      # Output: john
```

---

#### Stage 4: Command Building

**File:** `src/parsing/command/token_to_cmd.c`

**Converts tokens to command structures:**

```c
typedef struct s_cmd_node {
    char            **cmd;          // Command and arguments
    t_file_list     *files;         // Redirections
    t_env_list      *env;           // Local environment variables
    struct s_cmd_node *next;        // Next command in pipeline
} t_cmd_node;
```

**Process:**
- Collect command arguments
- Separate redirections into `t_file_list`
- Handle environment assignments: `VAR=value cmd`
- Build linked list for pipelines

**Example command:** `ls -la > out.txt | grep "file"`

Creates two `t_cmd_node` structures:
1. `cmd: ["ls", "-la"]`, `files: [OUTFILE: "out.txt"]`
2. `cmd: ["grep", "file"]`, `files: []`

---

### 4. **Heredoc Processing** (`src/parsing/command/read_heredoc.c`)

**What are heredocs?**
```bash
cat << EOF
Line 1
Line 2
EOF
```

**Processing flow:**

```c
char *read_heredoc_content(char *delimiter, t_shell_state *shell)
```

1. **Read input** line by line until delimiter
2. **Expand variables** (unless delimiter is quoted)
3. **Store content** in memory
4. **Signal handling** - Ctrl+C interrupts heredoc

**Delimiter quoting:**
```bash
<< EOF      # Variables expand
<< 'EOF'    # Variables don't expand (quoted)
```

**Files involved:**
- `read_heredoc.c` - Main reading logic
- `heredoc_utils.c` - Quote detection
- `exec_external_handler1.c` - Expansion

---

### 5. **Command Execution**

#### A. Single Command (`main/single_cmd.c`)

**Built-in commands** (executed in parent process):
- `cd` - Change directory
- `export` - Set environment variables
- `unset` - Remove environment variables
- `exit` - Exit shell

**Why in parent?** These commands modify shell state.

**Process:**
```c
int handle_single_command(t_cmd_node *cmd, t_env_list *env, t_shell_state *shell)
```

1. Set up redirections (`single_cmd_setup.c`)
2. Execute built-in OR fork for external command
3. Restore file descriptors

**Example: `export VAR=value`**
- No fork needed
- Modifies environment directly
- Updates `t_env_list`

---

#### B. Pipeline Execution (`main/pipeline.c`)

**File:** `src/execution/executor_part/exec_pipeline_helpers.c`

**Command:** `ls | grep txt | wc -l`

**Process:**
```c
int exec_pipeline(t_cmd_list *cmdlst, char **envp, t_shell_state *shell)
```

**Steps:**

1. **Create pipes** (n-1 pipes for n commands)
```c
int **pipes = allocate_pipes(ncmds, shell);
if (create_pipes(pipes, ncmds, shell) != 0)
    return (1);
```

2. **Fork children** for each command
```c
pid_t pids[3];  // For 3 commands
```

3. **Set up I/O for each child:**
   - First command: stdin → read end of pipe 0
   - Middle command: pipe 0 read → pipe 1 write
   - Last command: pipe n-1 read → stdout

4. **Execute commands** in children
5. **Close all pipes** in parent
6. **Wait for all children**
```c
int status = wait_children(pids, ncmds, shell);
```

**Pipe diagram:**
```
ls → [pipe0] → grep → [pipe1] → wc
```

---

#### C. Redirections (`src/execution/executor_part/exec_redirections.c`)

**Types:**

| Operator | Type | Behavior |
|----------|------|----------|
| `<` | Input | Read from file |
| `>` | Output | Truncate and write |
| `>>` | Append | Append to file |
| `<<` | Heredoc | Read from inline input |

**Priority rule:** Last redirection wins
```bash
ls > out1.txt > out2.txt  # Only writes to out2.txt
```

**Implementation:**
```c
int setup_redirections(char **args, int *in_fd, int *out_fd, t_shell_state *shell)
```

**Process:**
1. Scan through command arguments
2. Find redirection operators
3. Open files with appropriate flags
4. Store file descriptors
5. Remove redirection tokens from args

**Error handling:**
- File doesn't exist: `No such file or directory`
- Permission denied: `Permission denied`
- Invalid syntax: `syntax error near token 'newline'`

---

#### D. Built-in Commands

**1. `echo` (`exec_echo.c`)**
```bash
echo [-n] [string ...]
```
- `-n`: No trailing newline
- Handles multiple `-n` flags

**2. `cd` (`exec_builtins1.c`)**
```bash
cd [directory]
```
- No args → Go to `$HOME`
- `-` → Go to `$OLDPWD`
- Updates `PWD` and `OLDPWD`

**3. `pwd` (`exec_builtins.c`)**
```bash
pwd
```
- Prints current working directory
- Uses `getcwd()`

**4. `export` (`exec_builtins2.c`)**
```bash
export [VAR[=value] ...]
```
- No args → Print all exported variables
- With `=` → Set variable
- Without `=` → Mark for export
- Validates identifier names

**5. `unset` (`exec_builtins4.c`)**
```bash
unset [VAR ...]
```
- Removes variables from environment
- Multiple variables supported

**6. `env` (`exec_builtins5.c`)**
```bash
env
```
- Prints all environment variables
- Format: `KEY=value`

**7. `exit` (`exec_builtins3.c`)**
```bash
exit [n]
```
- Exit with status code
- Validates numeric argument
- Too many args → Error

---

#### E. External Commands (`exec_external_handler.c`)

**Command:** `ls -la`

**Process:**
```c
void exec_external(char **args, char **envp, t_shell_state *shell)
```

**Steps:**

1. **Find executable** (`exec_path.c`)
```c
char *find_in_path(char *cmd, t_shell_state *shell)
```
   - If path contains `/`: Use directly
   - Otherwise: Search in `$PATH` directories

2. **Check permissions**
```c
static int check_exec_errors(char **args, char *exec_path, t_shell_state *shell)
```
   - File exists? (`F_OK`)
   - Executable? (`X_OK`)

3. **Execute with `execve()`**
```c
execve(exec_path, args, envp);
```

**Exit codes:**
- `127`: Command not found
- `126`: Permission denied
- `130`: Interrupted by signal (Ctrl+C)

---

### 6. **Signal Handling** (`src/execution/executor_part/signals.c`)

**Global variable:**
```c
volatile sig_atomic_t g_signal_status = 0;
```

**Signal handlers:**

1. **Parent (interactive mode):**
```c
void parent_sigint_handler(int signo)
```
- Ctrl+C → New prompt line
- Ctrl+D → Exit shell
- Ctrl+\ → Ignored

2. **Child processes:**
```c
void sigint_exit(int sig)
```
- Ctrl+C → Exit with status 130
- Inherits signal from parent

3. **Heredoc mode:**
```c
void heredoc_sigint_handler(int sig)
```
- Ctrl+C → Cancel heredoc input
- Sets `g_signal_status = 130`

**Files:**
- `signals.c` - Main handlers
- `signals2.c` - Setup functions

---

### 7. **Garbage Collection** (`Garbage_Collector/`)

**Purpose:** Automatic memory management to prevent leaks.

**Structure:**
```c
typedef struct s_gc_node {
    void              *ptr;      // Pointer to allocated memory
    t_gc_type         type;      // GC_MEM, GC_FD, GC_PID
    struct s_gc_node  *next;
} t_gc_node;

typedef struct s_gc {
    t_gc_node  *head;
    t_gc_node  *persistent_head;  // Not freed on gc_clear()
    size_t     count;
} t_gc;
```

**Key functions:**

1. **Initialization:**
```c
t_gc *gc_init(void)  // Create garbage collector
```

2. **Allocation:**
```c
void *gc_malloc(t_gc *gc, size_t size)         // Track memory
char *gc_strdup(t_gc *gc, const char *s)       // Track string
int gc_open(t_gc *gc, const char *path, ...)   // Track file descriptor
```

3. **Cleanup:**
```c
void gc_clear(t_gc *gc)      // Free temporary allocations
void gc_cleanup(t_gc *gc)    // Free everything and destroy
```

**Lifecycle:**
- `gc_malloc()` → Add to linked list
- `gc_clear()` → Free temporary nodes (after each command)
- `gc_cleanup()` → Free all nodes (on exit)

**Why it's important:**
- No manual `free()` calls needed
- Prevents leaks in error cases
- Simplifies memory management
- Tracks file descriptors too

**Files:**
- `garbage_collector.c` - Core functions
- `garbage_collector_utils.c` - String utilities
- `garbage_collector_parser.c` - Parser-specific allocations

---

## Key Components

### Environment Variables (`main/env_utils.c`)

**Structure:**
```c
typedef struct s_env_node {
    char              *key;
    char              *value;
    struct s_env_node *next;
} t_env_node;

typedef struct s_env_list {
    t_env_node *head;
    t_env_node *tail;
    size_t     size;
    pid_t      *pid;
} t_env_list;
```

**Functions:**
- `env_list_to_array()` - Convert list to `char **` for `execve()`
- `merge_env_arrays()` - Merge local and global environment

---

### Token Types (`include/parser.h`)

```c
typedef enum e_toktype {
    TK_WORD,       // Regular word/command
    TK_BUILTIN,    // Built-in command
    S_QUOTES,      // Single-quoted string
    D_QUOTES,      // Double-quoted string
    TK_INFILE,     // < operator
    TK_OUTFILE,    // > operator
    TK_HEREDOC,    // << operator
    TK_APPEND,     // >> operator
    TK_PIPE,       // | operator
} t_toktype;
```

---

### Shell State (`include/executor.h`)

```c
typedef struct s_shell_state {
    char            *exported_vars[MAX_EXPORTED];
    int             exported_count;
    int             last_status;        // Exit code of last command
    t_env_list      *env;               // Environment variables
    int             is_interactive;     // Terminal vs pipe input
    char            **current_envp;
    char            *current_line;      // Current input line
    t_gc            *gc;                // Garbage collector
} t_shell_state;
```

---

## Evaluation Guide

### What to Say During Evaluation

#### 1. **Project Overview**
> "Minishell is a simplified shell that mimics bash. It reads commands, parses them into tokens, expands variables, and executes them with proper handling of pipes, redirections, and signals."

#### 2. **Main Workflow**
> "The workflow has 7 main stages:
> 1. **Initialize** - Set up garbage collector, environment, signals
> 2. **Read input** - Use readline or stdin
> 3. **Tokenize** - Break input into tokens (words, operators)
> 4. **Parse** - Convert tokens to command structures
> 5. **Expand** - Replace variables with values
> 6. **Execute** - Run built-ins or fork for external commands
> 7. **Cleanup** - Free temporary memory, repeat"

#### 3. **Parsing Explanation**
> "We parse in three steps:
> 1. **Lexing** - Tokenize the input string
> 2. **Syntax checking** - Validate pipe and redirection syntax
> 3. **Command building** - Create command nodes with arguments and redirections
>
> Quotes are handled specially - single quotes prevent expansion, double quotes allow it."

#### 4. **Variable Expansion**
> "We expand `$VAR` to its value, `$?` to the last exit code, and `$$` to the process ID. This happens after tokenization but before execution. Single-quoted strings are protected from expansion."

#### 5. **Execution Strategy**
> "Built-ins like `cd`, `export`, and `exit` run in the parent process because they need to modify shell state. External commands fork a child process. Pipelines create multiple children connected by pipes."

#### 6. **Pipeline Handling**
> "For `cmd1 | cmd2 | cmd3`:
> 1. Create 2 pipes (n-1 for n commands)
> 2. Fork 3 children
> 3. Connect cmd1 stdout → pipe1 write
> 4. Connect pipe1 read → cmd2 stdin, cmd2 stdout → pipe2 write
> 5. Connect pipe2 read → cmd3 stdin
> 6. Parent closes all pipes and waits"

#### 7. **Signal Handling**
> "We have three signal modes:
> - **Interactive**: Ctrl+C displays new prompt
> - **Child process**: Ctrl+C terminates with exit 130
> - **Heredoc**: Ctrl+C cancels heredoc input
>
> We use a global variable `g_signal_status` to communicate between signal handlers and main loop."

#### 8. **Memory Management**
> "We use a custom garbage collector that tracks all allocations in a linked list. Each command gets temporary allocations that are freed with `gc_clear()`. On exit, everything is freed with `gc_cleanup()`. This prevents leaks even when errors occur."

#### 9. **Error Handling**
> "Every system call is checked. Parser errors show syntax error messages. Execution errors show appropriate messages (command not found, permission denied, etc.) and set correct exit codes (127, 126, etc.)."

#### 10. **Testing Approach**
> "Test with:
> - Simple commands: `ls`, `pwd`
> - Pipes: `ls | grep txt`
> - Redirections: `echo test > file`
> - Variables: `echo $USER $PWD`
> - Quotes: `echo '$USER'` vs `echo "$USER"`
> - Signals: Ctrl+C, Ctrl+D
> - Edge cases: Empty input, only spaces, syntax errors"

---

### Common Questions & Answers

**Q: Why use a garbage collector instead of manual free?**
> "It simplifies memory management, especially in error cases. When a command fails mid-execution, we don't need to manually track and free every allocation. The GC ensures everything is cleaned up."

**Q: How do you handle quote parsing?**
> "We store segments with types: `SEG_SING` (single quote), `SEG_DOU` (double quote), `SEG_NO` (no quote). During expansion, we only expand variables in `SEG_DOU` and `SEG_NO` segments."

**Q: Why are some built-ins executed in parent?**
> "`cd`, `export`, `unset`, and `exit` modify the shell's state (working directory, environment, exit status). If we fork, changes would only affect the child process, not the shell itself."

**Q: How do you prevent file descriptor leaks in pipelines?**
> "The garbage collector tracks file descriptors. After creating pipes and forking, the parent closes all pipe ends. Children close unused ends. On command completion, `gc_clear()` closes any remaining tracked FDs."

**Q: What happens with `$?` in a pipeline?**
> "`$?` stores the exit status of the last command in the pipeline. For `cmd1 | cmd2 | cmd3`, it's the exit status of `cmd3`."

**Q: How do you handle heredocs with expansion?**
> "If the delimiter has quotes (`<< 'EOF'`), we don't expand variables. Otherwise, we expand `$VAR` to its value while reading heredoc content. The content is stored in memory until execution."

---

### Demo Script

```bash
# Basic commands
$ ./minishell
minishell$ pwd
minishell$ echo Hello World
minishell$ ls -la

# Variable expansion
minishell$ echo $USER
minishell$ echo "$USER works in $PWD"
minishell$ echo '$USER'  # No expansion

# Pipes
minishell$ ls | grep Makefile
minishell$ cat Makefile | head -5 | wc -l

# Redirections
minishell$ echo "test" > out.txt
minishell$ cat < out.txt
minishell$ echo "more" >> out.txt

# Heredoc
minishell$ cat << EOF
> Line 1
> Line 2
> EOF

# Built-ins
minishell$ export VAR=value
minishell$ echo $VAR
minishell$ cd /tmp
minishell$ pwd
minishell$ unset VAR

# Signals
minishell$ cat  # Press Ctrl+C (should return to prompt)
minishell$ exit
```

---

### File Structure Summary

**Core execution flow:**
1. `main/main.c` → Entry point
2. `main/main_loop.c` → Read-eval loop
3. `main/input_processing.c` → Parse and execute
4. `src/parsing/lexing/tokenize.c` → Tokenization
5. `src/parsing/command/token_to_cmd.c` → Command building
6. `main/single_cmd.c` / `main/pipeline.c` → Execution

**Key utilities:**
- `Garbage_Collector/` - Memory management
- `src/execution/executor_part/signals.c` - Signal handling
- `src/execution/executor_part/exec_builtins*.c` - Built-in commands
- `src/parsing/command/expand_env.c` - Variable expansion

---

## Quick Reference

### Build

```bash
make        # Compile
make clean  # Remove objects
make fclean # Full clean
make re     # Recompile
```

### Run

```bash
./minishell                    # Interactive mode
echo "ls" | ./minishell        # Non-interactive
```

### Exit Codes

- `0` - Success
- `1` - General error
- `126` - Permission denied
- `127` - Command not found
- `130` - Interrupted by Ctrl+C

---

## Summary

Minishell demonstrates understanding of:
- **Process management** (fork, exec, wait, pipes)
- **File descriptors** and redirections
- **Signal handling** in Unix
- **Memory management** with custom allocator
- **Parsing techniques** (lexing, tokenizing)
- **Shell behavior** mimicking bash

The project is structured in clear layers: parsing → execution → cleanup, with proper error handling and memory management throughout.

---

## License

This project is part of the 42 school curriculum.
