##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Jorge Solla Rubiales <jorgesolla@gmail.com>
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
        'desc': 'HDMI Consumer Electronics Control (CEC) protocol.',
        'longname': 'HDMI-CEC',
        'doc': '''
The Consumer Electronics Control (CEC) protocol allows users to command and
control devices connected through HDMI.
''',
    },
    'zh_CN': {
        'desc': 'HDMI 消费电子控制（CEC）协议。',
        'doc': '''
消费电子控制（CEC）协议允许用户对通过 HDMI 连接的设备进行命令与控制。
''',
    },
    'de_DE': {
        'desc': 'HDMI Consumer Electronics Control (CEC).',
        'doc': '''
Das Protokoll Consumer Electronics Control (CEC) erlaubt es, über HDMI verbundene Geräte zu steuern und zu bedienen.
''',
    },
    'ru_RU': {
        'desc': 'Протокол Consumer Electronics Control (CEC) для HDMI.',
        'doc': '''
Протокол Consumer Electronics Control (CEC) позволяет отдавать команды устройствам, подключённым по HDMI, и управлять ими.
''',
    },
    'es_MX': {
        'desc': 'Protocolo Consumer Electronics Control (CEC) de HDMI.',
        'doc': '''
El protocolo Consumer Electronics Control (CEC) permite enviar comandos y controlar los dispositivos conectados mediante HDMI.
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
