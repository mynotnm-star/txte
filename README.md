# txte 0.1

A TUI code editor written in C. Somewhere between Vim/Neovim and an IDE like VS Code.

This is the first test release—there aren't many features yet, but I plan to keep developing the project.

## Installation

Ubuntu / Debian:

```
sudo apt install build-essential pkg-config libnotcurses-dev libnotcurses-core-dev
make
```

Arch / Manjaro:

```
sudo pacman -S --needed base-devel notcurses
make
```

Fedora:

```
sudo dnf install gcc make pkgconf notcurses-devel
make
```

NixOS:

```
nix-shell --run make
```

## Usage

```
./build/txte
./build/txte file.c
```
