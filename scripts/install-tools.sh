set -euo pipefail
mkdir -p .tools/{py,lisp}
if ! command -v sbcl >/dev/null; then
  if [[ $(uname -sm) != 'Linux x86_64' ]] || ! command -v dpkg-deb >/dev/null; then
    echo 'Install SBCL 2.5.2 or later (macOS: brew install sbcl)' >&2; exit 1
  fi
  curl -fsSL https://deb.debian.org/debian/pool/main/s/sbcl/sbcl_2.5.2-1_amd64.deb -o .tools/sb.deb
  dpkg-deb -x .tools/sb.deb .tools
  export SBCL_HOME=$PWD/.tools/usr/lib/sbcl
fi
packages=()
[[ $(zig version 2>/dev/null || true) == 0.14.* ]] || packages+=(ziglang==0.14.1)
command -v clang-format >/dev/null || packages+=(clang-format==19.1.7)
command -v clang-tidy >/dev/null || packages+=(clang-tidy==19.1.0)
python3 -c 'import clang.cindex as c; c.Index.create()' 2>/dev/null || packages+=(libclang==18.1.1)
if (( ${#packages[@]} )); then
  python3 -m pip install --target .tools/py "${packages[@]}"
fi
load_coalton() {
  sbcl --dynamic-space-size 3072 --non-interactive --eval '(require :asdf)' --eval '(asdf:load-system :coalton)' >.tools/load.log 2>&1
}
if ! load_coalton; then
  while read -r url; do
    file=.tools/${url##*/}
    if [[ ! -f $file.done ]]; then
      curl -fsSL "$url" -o "$file"
      tar xzf "$file" -C .tools/lisp
      touch "$file.done"
    fi
  done <scripts/deps
  load_coalton || { tail -60 .tools/load.log; exit 1; }
fi
zig version
clang-format --version
clang-tidy --version
