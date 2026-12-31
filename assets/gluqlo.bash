# bash completion for gluqlo. Source it, or install to
# /usr/share/bash-completion/completions/gluqlo (make install does this).

# Locate the gluqlo binary: PATH first, then the xscreensaver install dirs.
_gluqlo_bin() {
  local c
  c=$(command -v gluqlo 2>/dev/null) && { echo "$c"; return; }
  for c in /usr/libexec/xscreensaver/gluqlo /usr/lib/xscreensaver/gluqlo \
           /usr/local/libexec/xscreensaver/gluqlo; do
    [[ -x "$c" ]] && { echo "$c"; return; }
  done
  echo gluqlo
}

_gluqlo() {
  local cur prev words cword
  _init_completion || return
  local bin
  bin=$(_gluqlo_bin)

  local opts="-help --help -version --version -root -window -window-id -w -h -r -s -noflip -flip
    -anykeyclose -ampm -24h -leadingzero -noleadingzero -noclock -clock
    -nodate -date -show-info -hide-info -no-info-desc -info-next -no-info-next
    -info -seed -effect -pause -time -shuffle -noshuffle -new -unreleased -lang"

  case "$prev" in
    -effect)
      # Complete the last comma-token: NAME or NAME:KIND. `list` is offered
      # only for the first token. Kinds come from `gluqlo -effect list`.
      local token="${cur##*,}" prefix=""
      [[ "$cur" == *,* ]] && prefix="${cur%,*},"
      if [[ "$token" == *:* ]]; then
        local name="${token%%:*}" kinds="${token#*:}" line range lo hi k
        line=$("$bin" -effect list 2>/dev/null | grep "^$name ")
        range="${line#*kinds }"; range="${range%)}"
        lo="${range%-*}"; hi="${range#*-}"
        if [[ -n "$line" && "$lo" =~ ^[0-9]+$ && "$hi" =~ ^[0-9]+$ ]]; then
          local matches=()
          for ((k = lo; k <= hi; k++)); do
            [[ "$k" == "$kinds"* ]] && matches+=("$prefix$name:$k")
          done
          COMPREPLY=($(compgen -W "${matches[*]}" -- "$cur"))
          return
        fi
        COMPREPLY=()
        return
      fi
      local names="list $("$bin" -effect list 2>/dev/null | awk '{print $1}')"
      COMPREPLY=($(compgen -W "$names" -P "$prefix" -- "$token"))
      return
      ;;
    -info)
      local token="${cur}" name
      if [[ "$token" == *:* ]]; then
        name="${token%%:*}"
        local kinds="${token#*:}" line range lo hi k
        line=$("$bin" -effect list 2>/dev/null | grep "^$name ")
        range="${line#*kinds }"; range="${range%)}"
        lo="${range%-*}"; hi="${range#*-}"
        if [[ -n "$line" && "$lo" =~ ^[0-9]+$ && "$hi" =~ ^[0-9]+$ ]]; then
          local matches=()
          for ((k = lo; k <= hi; k++)); do
            [[ "$k" == "$kinds"* ]] && matches+=("$name:$k")
          done
          COMPREPLY=($(compgen -W "${matches[*]}" -- "$cur"))
          return
        fi
        COMPREPLY=()
        return
      fi
      COMPREPLY=($(compgen -W "$("$bin" -effect list 2>/dev/null | awk '{print $1}')" -- "$cur"))
      return
      ;;
    -seed)
      COMPREPLY=($(compgen -W "random" -- "$cur"))
      return
      ;;
    -lang)
      COMPREPLY=($(compgen -W "en fr" -- "$cur"))
      return
      ;;
    -r)
      COMPREPLY=($(compgen -W "640x480 800x600 1024x768 1280x720 1920x1080 2560x1440 3840x2160" -- "$cur"))
      return
      ;;
    -s)
      COMPREPLY=($(compgen -W "0.5 0.75 1 1.25 1.5 2 3 4" -- "$cur"))
      return
      ;;
    -pause|-time)
      COMPREPLY=($(compgen -W "0 0.5 1 2 4 5 10 15 30 60 120 300" -- "$cur"))
      return
      ;;
    -w|-h|-window-id)
      return
      ;;
  esac

  if [[ "$cur" == -* ]]; then
    COMPREPLY=($(compgen -W "$opts" -- "$cur"))
    return
  fi
  COMPREPLY=()
}
complete -F _gluqlo gluqlo