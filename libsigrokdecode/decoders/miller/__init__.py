##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Christoph Rackwitz <christoph.rackwitz@rwth-aachen.de>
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

import os

_TEXTS = {
    'en': {
        'desc': 'Miller encoding protocol.',
        'longname': 'Miller encoding',
        'doc': '''
The Miller protocol decoder supports (modified) Miller encoded data.

E.g. used in NFC communication at 106 kbaud.
''',
    },
    'zh_CN': {
        'desc': '米勒编码协议。',
        'longname': '米勒编码',
        'doc': '''
米勒协议解码器支持（改进型）米勒编码的数据。

例如用于 106 kbaud 的 NFC 通信。
''',
    },
    'de_DE': {
        'desc': 'Miller-Kodierung.',
        'longname': 'Miller-Kodierung',
        'doc': '''
Der Miller-Protokoll-Decoder unterstützt (modifiziert) Miller-kodierte Daten.

Er wird z. B. in der NFC-Kommunikation mit 106 kbaud eingesetzt.
''',
    },
    'ru_RU': {
        'desc': 'Протокол кодирования Миллера.',
        'longname': 'кодирование Миллера',
        'doc': '''
Декодер протокола Miller поддерживает данные в (модифицированном) коде Миллера.

Например, он применяется в связи NFC на скорости 106 кбод.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de codificación Miller.',
        'longname': 'codificación Miller',
        'doc': '''
El decodificador del protocolo Miller admite datos codificados en Miller (modificado).

Por ejemplo, se emplea en la comunicación NFC a 106 kbaudios.
''',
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
