##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Marcus Comstedt <marcus@mc.pp.se>
##
## This program is free software; you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation; either version 2 of the License, or
## (at your option) any later version.
##
## This program is distributed in the hope that it will be useful,
## but WITHOUT ANY WARRANTY; without even the implied warranty of
## MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
## GNU General Public License for more details.
##
## You should have received a copy of the GNU General Public License
## along with this program; if not, see <http://www.gnu.org/licenses/>.
##

'''
This protocol decoder can decode the Commodore serial IEEE-488 (IEC)
protocol.
'''

##
## The panel shows the module docstring and the short description of the
## Decoder class as they are, so the language has to be put into place here.
## set_language() is what the frontend calls when the user changes language;
## the module also calls it once with the language the frontend started with.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Commodore serial IEEE-488 (IEC) bus protocol.',
        'longname': 'Commodore IEC bus',
        'doc': '''This protocol decoder can decode the Commodore serial IEEE-488 (IEC)
protocol.''',
    },
    'zh_CN': {
        'desc': 'Commodore 串行 IEEE-488（IEC）总线协议。',
        'longname': 'Commodore IEC 总线',
        'doc': '''本协议解码器可以解析 Commodore 串行 IEEE-488（IEC）协议。

这是 Commodore 8 位机上连接磁盘驱动器与打印机的总线，用 ATN、CLK、
DATA 三根线完成握手与数据传输。''',
    },
    'de_DE': {
        'desc': 'Serielles IEEE-488-(IEC-)Busprotokoll von Commodore.',
        'longname': 'Commodore-IEC-Bus',
        'doc': '''Dieser Protokolldecoder kann das serielle IEEE-488-(IEC-)Protokoll
von Commodore decodieren.''',
    },
    'es_MX': {
        'desc': 'Protocolo del bus serie IEEE-488 (IEC) de Commodore.',
        'longname': 'Bus IEC de Commodore',
        'doc': '''Este decodificador de protocolo puede decodificar el protocolo serie
IEEE-488 (IEC) de Commodore.''',
    },
    'ru_RU': {
        'desc': 'Последовательный протокол шины IEEE-488 (IEC) от Commodore.',
        'longname': 'Шина IEC (Commodore)',
        'doc': '''Этот декодер протокола разбирает последовательный протокол
IEEE-488 (IEC) от Commodore.''',
    },
}

from .pd import Decoder


def set_language(language=None):
    """Pick the texts for a language tag such as "zh_CN".

    Any number of languages can be in _TEXTS; a tag that is not there falls
    back to its base language and then to English, so a decoder translated
    into some languages only is never left blank.
    """
    tag = (language or 'en').replace('-', '_')

    texts = _TEXTS.get(tag)
    if texts is None:
        base = tag.split('_')[0]
        texts = next((v for k, v in _TEXTS.items()
                      if k.split('_')[0] == base), None)
    texts = texts or _TEXTS['en']

    globals()['__doc__'] = texts['doc']
    Decoder.desc = texts['desc']
    Decoder.longname = texts.get('longname') or _TEXTS['en']['longname']


set_language(os.environ.get('U3_UI_LANG'))
