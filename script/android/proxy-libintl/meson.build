project('proxy-libintl', 'c', version: '0.1',
  meson_version: '>= 0.49.0')

inc = include_directories('.')

libintl = static_library('intl', 'libintl.c',
  include_directories: inc,
  c_args: ['-DFORMAT_STRING', '-DPIC'],
  pic: true)

intl_dep = declare_dependency(
  link_with: libintl,
  include_directories: inc)

meson.override_dependency('intl', intl_dep)
