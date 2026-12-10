##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019-2020 Philip Åkesson <philip.akesson@gmail.com>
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
        'desc': 'Texas Instruments SDQ. The SDQ protocol is also used by Apple.',
        'longname': 'Texas Instruments SDQ',
        'doc': '''
The SDQ protocol was developed by Texas Instruments, and is used in
devices like battery pack authentication. Apple uses SDQ in MagSafe
and Lightning connectors, as well as some batteries.

See https://www.ti.com/lit/ds/symlink/bq26100.pdf for details.
''',
    },
    'zh_CN': {
        'desc': 'Texas Instruments SDQ。SDQ 协议也为 Apple 所使用。',
        'doc': '''
SDQ 协议由 Texas Instruments 开发，用于电池组认证等场合。Apple 在 MagSafe 与 Lightning 连接器以及部分电池中使用 SDQ。

详情参见 https://www.ti.com/lit/ds/symlink/bq26100.pdf。
''',
    },
    'de_DE': {
        'desc': 'Texas Instruments SDQ. Das SDQ-Protokoll wird auch von Apple verwendet.',
        'doc': '''
Das SDQ-Protokoll wurde von Texas Instruments entwickelt und wird etwa zur Authentifizierung von Akkupacks eingesetzt. Apple verwendet SDQ in MagSafe- und Lightning-Anschlüssen sowie in manchen Akkus.

Details unter https://www.ti.com/lit/ds/symlink/bq26100.pdf.
''',
    },
    'ru_RU': {
        'desc': 'Texas Instruments SDQ. Протокол SDQ использует и Apple.',
        'doc': '''
Протокол SDQ разработан Texas Instruments и применяется, например, для аутентификации аккумуляторных батарей. Apple использует SDQ в разъёмах MagSafe и Lightning, а также в некоторых аккумуляторах.

Подробности см. на https://www.ti.com/lit/ds/symlink/bq26100.pdf.
''',
    },
    'es_MX': {
        'desc': 'Texas Instruments SDQ. Apple también usa el protocolo SDQ.',
        'doc': '''
El protocolo SDQ lo desarrolló Texas Instruments y se usa, por ejemplo, en la autenticación de baterías. Apple emplea SDQ en los conectores MagSafe y Lightning, así como en algunas baterías.

Para más detalles, véase https://www.ti.com/lit/ds/symlink/bq26100.pdf.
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
