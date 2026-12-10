##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Vesa-Pekka Palmu <vpalmu@depili.fi>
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
        'desc': 'Amulet Technologies LCD controller ASCII protocol.',
        'longname': 'Amulet LCD ASCII',
        'doc': '''
This decoder stacks on top of the 'uart' PD and decodes the ASCII protocol
for Amulet LCD display controllers.

Currently the decoder treats both RX and TX the same way, decoding all
message types.
''',
    },
    'zh_CN': {
        'desc': 'Amulet Technologies LCD 控制器 ASCII 协议。',
        'doc': '''
本解码器叠加在「uart」协议解码器之上，用于解码 Amulet LCD 显示控制器的 ASCII 协议。

目前解码器对 RX 与 TX 一视同仁，会解码所有报文类型。
''',
    },
    'de_DE': {
        'desc': 'ASCII-Protokoll für LCD-Controller von Amulet Technologies.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'uart'-Protokoll-Decoder und dekodiert das ASCII-Protokoll für LCD-Anzeigecontroller von Amulet.

Derzeit behandelt der Decoder RX und TX gleich und dekodiert alle Nachrichtentypen.
''',
    },
    'ru_RU': {
        'desc': 'Протокол ASCII для ЖК-контроллеров Amulet Technologies.',
        'doc': '''
Этот декодер работает поверх декодера протокола «uart» и декодирует протокол ASCII для контроллеров ЖК-дисплеев Amulet.

В настоящее время декодер обрабатывает RX и TX одинаково, декодируя все типы сообщений.
''',
    },
    'es_MX': {
        'desc': 'Protocolo ASCII de los controladores LCD de Amulet Technologies.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «uart» y decodifica el protocolo ASCII de los controladores de pantalla LCD de Amulet.

Por ahora el decodificador trata RX y TX del mismo modo, decodificando todos los tipos de mensaje.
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
