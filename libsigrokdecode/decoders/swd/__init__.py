##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Angus Gratton <gus@projectgus.com>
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
        'desc': 'Two-wire protocol for debug access to ARM CPUs.',
        'longname': 'Serial Wire Debug',
        'doc': '''
This PD decodes the ARM SWD (version 1) protocol, as described in the
"ARM Debug Interface v5.2" Architecture Specification.

Not supported:
 * Turnaround periods other than the default 1, as set in DLCR.TURNROUND
   (should be trivial to add)
 * SWD protocol version 2 (multi-drop support, etc.)

Details:
http://infocenter.arm.com/help/index.jsp?topic=/com.arm.doc.ihi0031c/index.html
(Registration required)
''',
    },
    'zh_CN': {
        'desc': '用于调试访问 ARM 处理器的两线协议。',
        'longname': '串行线调试',
        'doc': '''
本协议解码器解码 ARM SWD（版本 1）协议，依据《ARM Debug Interface v5.2》体系结构规范。

不支持的内容：
 * 除默认值 1 之外的周转周期（由 DLCR.TURNROUND 设定）（增加该支持应当不难）
 * SWD 协议版本 2（多分支支持等）

详情：
http://infocenter.arm.com/help/index.jsp?topic=/com.arm.doc.ihi0031c/index.html
（需要注册）
''',
    },
    'de_DE': {
        'desc': 'Zweidraht-Protokoll für den Debug-Zugriff auf ARM-CPUs.',
        'longname': 'Serial Wire Debug',
        'doc': '''
Dieser Protokoll-Decoder dekodiert das ARM-SWD-Protokoll (Version 1) gemäß der Architektur-Spezifikation "ARM Debug Interface v5.2".

Nicht unterstützt:
 * Turnaround-Zeiträume außer dem Standardwert 1 gemäß DLCR.TURNROUND (der Aufwand wäre wohl gering)
 * SWD-Protokollversion 2 (Multi-Drop-Unterstützung usw.)

Details:
http://infocenter.arm.com/help/index.jsp?topic=/com.arm.doc.ihi0031c/index.html
(Registrierung erforderlich)
''',
    },
    'ru_RU': {
        'desc': 'Двухпроводный протокол отладочного доступа к процессорам ARM.',
        'longname': 'последовательная отладочная линия',
        'doc': '''
Этот декодер протокола декодирует протокол ARM SWD (версия 1) согласно спецификации архитектуры «ARM Debug Interface v5.2».

Не поддерживается:
 * периоды разворота, отличные от значения по умолчанию 1, задаваемого в DLCR.TURNROUND (добавить это, вероятно, несложно)
 * версия 2 протокола SWD (поддержка multi-drop и др.)

Подробности:
http://infocenter.arm.com/help/index.jsp?topic=/com.arm.doc.ihi0031c/index.html
(требуется регистрация)
''',
    },
    'es_MX': {
        'desc': 'Protocolo de dos hilos para el acceso de depuración a CPU ARM.',
        'longname': 'depuración por línea serie',
        'doc': '''
Este decodificador de protocolo decodifica el protocolo ARM SWD (versión 1), según la especificación de arquitectura «ARM Debug Interface v5.2».

No se admite:
 * periodos de conmutación distintos del valor predeterminado 1, fijado en DLCR.TURNROUND (añadirlo debería ser sencillo)
 * la versión 2 del protocolo SWD (compatibilidad multi-drop, etc.)

Detalles:
http://infocenter.arm.com/help/index.jsp?topic=/com.arm.doc.ihi0031c/index.html
(es necesario registrarse)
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
