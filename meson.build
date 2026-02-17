project('nonos-compositor', 'c', default_options: ['warning_level=2'])

wlroots = dependency('wlroots')
wayland = dependency('wayland-server')

add_project_arguments('-DWLR_USE_UNSTABLE', language: 'c')

wayland_scanner = find_program('wayland-scanner')

xdg_shell_xml = '/usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml'

xdg_shell_header = custom_target(
  'xdg-shell-header',
  input: xdg_shell_xml,
  output: 'xdg-shell-protocol.h',
  command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@']
)

sources = [
  'src/main.c',
  'src/server.c',
  'src/output.c',
  'src/input.c',
  'src/view.c',
  'src/xdg_shell.c',
  xdg_shell_header
]

inc = include_directories(
  'include',
  '.'
)

executable(
  'nonos-compositor',
  sources: sources,
  include_directories: inc,
  dependencies: [wlroots, wayland],
  install: true
)