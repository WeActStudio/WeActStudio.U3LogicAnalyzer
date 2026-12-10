##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Mike Jagdis <mjagdis@eris-associates.co.uk>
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
        'desc': 'STM8 Single Wire Interface Module (SWIM) protocol.',
        'longname': 'STM8 SWIM bus',
        'doc': '''
SWIM is a single wire interface for STM8 series 8-bit microcontrollers
that allows non-intrusive read/wite access to be performed on-the-fly
to the memory and registers of the MCU for debug and flashing purposes.

See the STMicroelectronics document UM0470 for details.
''',
    },
    'zh_CN': {
        'desc': 'STM8 单线接口模块（SWIM）协议。',
        'longname': 'STM8 SWIM 总线',
        'doc': '''
SWIM 是 STM8 系列 8 位单片机的单线接口，可以在运行过程中以非侵入方式读写单片机的存储器与寄存器，用于调试与烧写。

详情参见 STMicroelectronics 文档 UM0470。
''',
    },
    'de_DE': {
        'desc': 'Single Wire Interface Module (SWIM) der STM8-Serie.',
        'longname': 'STM8-SWIM-Bus',
        'doc': '''
SWIM ist eine Eindraht-Schnittstelle für 8-Bit-Mikrocontroller der STM8-Serie, die im laufenden Betrieb einen nicht-intrusiven Lese- und Schreibzugriff auf Speicher und Register des MCU zum Debuggen und Programmieren erlaubt.

Details finden sich im Dokument UM0470 von STMicroelectronics.
''',
    },
    'ru_RU': {
        'desc': 'Протокол однопроводного интерфейсного модуля (SWIM) STM8.',
        'longname': 'шина STM8 SWIM',
        'doc': '''
SWIM — однопроводный интерфейс для 8-битных микроконтроллеров серии STM8, позволяющий без вмешательства в работу читать и записывать память и регистры МК на ходу, для отладки и прошивки.

Подробности см. в документе STMicroelectronics UM0470.
''',
    },
    'es_MX': {
        'desc': 'Protocolo del módulo de interfaz de un solo hilo (SWIM) de STM8.',
        'longname': 'bus STM8 SWIM',
        'doc': '''
SWIM es una interfaz de un solo hilo para los microcontroladores de 8 bits de la serie STM8 que permite el acceso de lectura y escritura sin intrusión y en marcha a la memoria y los registros del MCU, con fines de depuración y grabación.

Para más detalles, véase el documento UM0470 de STMicroelectronics.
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
