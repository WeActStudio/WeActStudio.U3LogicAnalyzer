##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Dave Craig <dcraig@brightsign.biz>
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
        'desc': 'HDCP protocol over HDMI.',
        'longname': 'HDCP over HDMI',
        'doc': '''
This decoder stacks on top of the 'i2c' PD and decodes HDCP messages.

Details:
https://www.digital-cp.com/sites/default/files/specifications/HDCP%20on%20HDMI%20Specification%20Rev2_2_Final1.pdf
''',
    },
    'zh_CN': {
        'desc': 'HDMI 上的 HDCP 协议。',
        'longname': '基于 HDMI 的 HDCP',
        'doc': '''
本解码器叠加在「i2c」协议解码器之上，用于解码 HDCP 消息。

详情：
https://www.digital-cp.com/sites/default/files/specifications/HDCP%20on%20HDMI%20Specification%20Rev2_2_Final1.pdf
''',
    },
    'de_DE': {
        'desc': 'HDCP-Protokoll über HDMI.',
        'longname': 'HDCP über HDMI',
        'doc': '''
Dieser Decoder arbeitet auf dem 'i2c'-Protokoll-Decoder und dekodiert HDCP-Nachrichten.

Details:
https://www.digital-cp.com/sites/default/files/specifications/HDCP%20on%20HDMI%20Specification%20Rev2_2_Final1.pdf
''',
    },
    'ru_RU': {
        'desc': 'Протокол HDCP поверх HDMI.',
        'longname': 'HDCP поверх HDMI',
        'doc': '''
Этот декодер работает поверх декодера протокола «i2c» и декодирует сообщения HDCP.

Подробности:
https://www.digital-cp.com/sites/default/files/specifications/HDCP%20on%20HDMI%20Specification%20Rev2_2_Final1.pdf
''',
    },
    'es_MX': {
        'desc': 'Protocolo HDCP sobre HDMI.',
        'longname': 'HDCP sobre HDMI',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «i2c» y decodifica los mensajes HDCP.

Detalles:
https://www.digital-cp.com/sites/default/files/specifications/HDCP%20on%20HDMI%20Specification%20Rev2_2_Final1.pdf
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
