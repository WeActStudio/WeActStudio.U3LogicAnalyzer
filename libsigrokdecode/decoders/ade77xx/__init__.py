##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Karl Palsson <karlp@etactica.com>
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
        'desc': 'Poly phase multifunction energy metering IC protocol.',
        'longname': 'Analog Devices ADE77xx',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes Analog Devices
ADE77xx command/responses.

The ADE77xx is a "Poly Phase Multifunction Energy Metering IC with Per Phase
Information".

This PD has been tested with an ADE7758 so far, support for other devices
from the ADE77xx series can be added in the future.
''',
    },
    'zh_CN': {
        'desc': '多相多功能电能计量芯片协议。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Analog Devices ADE77xx 的命令与响应。

ADE77xx 是「带分相信息的多相多功能电能计量芯片」。

本协议解码器目前只在 ADE7758 上验证过，后续可以增加对 ADE77xx 系列其他器件的支持。
''',
    },
    'de_DE': {
        'desc': 'Protokoll für Mehrphasen-Multifunktions-Energiemess-ICs.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert Befehle und Antworten des Analog Devices ADE77xx.

Der ADE77xx ist ein "Poly Phase Multifunction Energy Metering IC with Per Phase Information", also ein mehrphasiger Multifunktions-Energiemess-IC mit Angaben je Phase.

Dieser Protokoll-Decoder wurde bisher mit einem ADE7758 getestet; Unterstützung für weitere Geräte der ADE77xx-Serie kann später ergänzt werden.
''',
    },
    'ru_RU': {
        'desc': 'Протокол многофазной многофункциональной микросхемы учёта электроэнергии.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует команды и ответы Analog Devices ADE77xx.

ADE77xx — это «многофазная многофункциональная микросхема учёта электроэнергии с данными по каждой фазе».

На данный момент этот декодер протокола проверен на ADE7758; поддержку других устройств серии ADE77xx можно добавить позже.
''',
    },
    'es_MX': {
        'desc': 'Protocolo del CI de medición de energía multifunción polifásico.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica los comandos y las respuestas del Analog Devices ADE77xx.

El ADE77xx es un «CI de medición de energía multifunción polifásico con información por fase».

Por ahora este decodificador de protocolo se ha probado con un ADE7758; más adelante se puede añadir compatibilidad con otros dispositivos de la serie ADE77xx.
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
