##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 fenugrec <fenugrec users.sourceforge.net>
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
        'desc': 'Renesas/Hitachi Advanced User Debugger (AUD) protocol.',
        'longname': 'Advanced User Debugger',
        'doc': '''
This protocol decoder decodes the AUD (Advanced User Debugger) interface
of certain Renesas / Hitachi microcontrollers, when set in Branch Trace mode.

AUD has two modes, this PD currently only supports "Branch Trace" mode.

Details:
http://www.renesas.eu/products/mpumcu/superh/sh7050/sh7058/Documentation.jsp
("rej09b0046 - SH7058 Hardware manual")
''',
    },
    'zh_CN': {
        'desc': 'Renesas/Hitachi 高级用户调试器（AUD）协议。',
        'longname': '高级用户调试器',
        'doc': '''
本协议解码器用于解码部分 Renesas / Hitachi 单片机在分支跟踪模式下的 AUD（高级用户调试器）接口。

AUD 有两种模式，本协议解码器目前只支持「分支跟踪」模式。

详情：
http://www.renesas.eu/products/mpumcu/superh/sh7050/sh7058/Documentation.jsp
（"rej09b0046 - SH7058 Hardware manual"）
''',
    },
    'de_DE': {
        'desc': 'Advanced-User-Debugger-(AUD-)Protokoll von Renesas/Hitachi.',
        'longname': 'Advanced User Debugger',
        'doc': '''
Dieser Protokoll-Decoder dekodiert die AUD-Schnittstelle (Advanced User Debugger) bestimmter Renesas-/Hitachi-Mikrocontroller im Branch-Trace-Modus.

AUD kennt zwei Modi; dieser Protokoll-Decoder unterstützt derzeit nur den Modus "Branch Trace".

Details:
http://www.renesas.eu/products/mpumcu/superh/sh7050/sh7058/Documentation.jsp
("rej09b0046 - SH7058 Hardware manual")
''',
    },
    'ru_RU': {
        'desc': 'Протокол Advanced User Debugger (AUD) от Renesas/Hitachi.',
        'longname': 'расширенный отладчик пользователя',
        'doc': '''
Этот декодер протокола декодирует интерфейс AUD (Advanced User Debugger) некоторых микроконтроллеров Renesas/Hitachi в режиме трассировки ветвлений.

У AUD два режима; в настоящее время этот декодер протокола поддерживает только режим «Branch Trace».

Подробности:
http://www.renesas.eu/products/mpumcu/superh/sh7050/sh7058/Documentation.jsp
("rej09b0046 - SH7058 Hardware manual")
''',
    },
    'es_MX': {
        'desc': 'Protocolo Advanced User Debugger (AUD) de Renesas/Hitachi.',
        'longname': 'depurador de usuario avanzado',
        'doc': '''
Este decodificador de protocolo decodifica la interfaz AUD (Advanced User Debugger) de ciertos microcontroladores Renesas/Hitachi cuando están configurados en modo de traza de ramificaciones.

AUD tiene dos modos; por ahora este decodificador de protocolo solo admite el modo «Branch Trace».

Detalles:
http://www.renesas.eu/products/mpumcu/superh/sh7050/sh7058/Documentation.jsp
("rej09b0046 - SH7058 Hardware manual")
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
