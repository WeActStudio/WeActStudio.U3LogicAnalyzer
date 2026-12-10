##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2013 Bert Vermeulen <bert@biot.com>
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
        'desc': 'XFP I²C management interface structures/protocol',
        'longname': '10 Gigabit Small Form Factor Pluggable Module (XFP)',
        'doc': '''
This PD decodes the XFP I²C management interface structures/protocol.

XFP modules include an I²C interface, used to monitor and control various
aspects of the module. The specification defines an I²C slave at address
0x50 (0xa0) which returns 128 bytes of a standard structure ("lower memory"),
and, after setting a table number in lower memory, a set of 256 "higher
memory" tables, which can be mapped to different subdevices on the XFP.

Only one table is defined in the specification: table 0x01, the default on
module startup. Other table are either reserved for future expansion, or
available for vendor-specific extensions. This decoder supports both lower
memory and table 0x01.

Details:
ftp://ftp.seagate.com/sff/INF-8077.PDF (XFP specification)
''',
    },
    'zh_CN': {
        'desc': 'XFP I²C 管理接口的结构与协议。',
        'longname': '10 吉比特小外形可插拔模块（XFP）',
        'doc': '''
本协议解码器解码 XFP I²C 管理接口的结构与协议。

XFP 模块包含一个 I²C 接口，用于监测与控制模块的各个方面。规范定义了一个位于地址 0x50（0xa0）的 I²C 从机，它返回 128 字节的标准结构（「低区存储器」）；在低区存储器中设定表号之后，还可以访问一组 256 个「高区存储器」表，这些表可以映射到 XFP 上的不同子设备。

规范中只定义了一张表：表 0x01，即模块启动时的默认表。其余表要么预留给将来扩展，要么供厂商自行扩展。本解码器同时支持低区存储器与表 0x01。

详情：
ftp://ftp.seagate.com/sff/INF-8077.PDF（XFP 规范）
''',
    },
    'de_DE': {
        'desc': 'Strukturen und Protokoll der XFP-I²C-Management-Schnittstelle.',
        'longname': '10-Gigabit-Steckmodul kleiner Bauform (XFP)',
        'doc': '''
Dieser Protokoll-Decoder dekodiert Strukturen und Protokoll der XFP-I²C-Management-Schnittstelle.

XFP-Module enthalten eine I²C-Schnittstelle, über die verschiedene Aspekte des Moduls überwacht und gesteuert werden. Die Spezifikation definiert einen I²C-Slave unter der Adresse 0x50 (0xa0), der 128 Byte einer Standardstruktur liefert ("unterer Speicher") und, nachdem im unteren Speicher eine Tabellennummer gesetzt wurde, eine Gruppe von 256 Tabellen des "oberen Speichers", die auf verschiedene Subgeräte des XFP abgebildet werden können.

In der Spezifikation ist nur eine Tabelle definiert: Tabelle 0x01, die Standardtabelle beim Start des Moduls. Weitere Tabellen sind entweder für künftige Erweiterungen reserviert oder für herstellerspezifische Ergänzungen frei. Dieser Decoder unterstützt sowohl den unteren Speicher als auch Tabelle 0x01.

Details:
ftp://ftp.seagate.com/sff/INF-8077.PDF (XFP-Spezifikation)
''',
    },
    'ru_RU': {
        'desc': 'Структуры и протокол интерфейса управления I²C модуля XFP.',
        'longname': '10-гигабитный модуль малого форм-фактора (XFP)',
        'doc': '''
Этот декодер протокола декодирует структуры и протокол интерфейса управления I²C модуля XFP.

Модули XFP содержат интерфейс I²C, служащий для контроля и управления различными аспектами работы модуля. Спецификация определяет ведомое устройство I²C по адресу 0x50 (0xa0), которое возвращает 128 байт стандартной структуры («нижняя память»), а после установки номера таблицы в нижней памяти — набор из 256 таблиц «верхней памяти», которые можно отобразить на различные подустройства XFP.

В спецификации определена только одна таблица: таблица 0x01, используемая по умолчанию при запуске модуля. Остальные таблицы либо зарезервированы под будущее расширение, либо доступны для расширений производителя. Этот декодер поддерживает как нижнюю память, так и таблицу 0x01.

Подробности:
ftp://ftp.seagate.com/sff/INF-8077.PDF (спецификация XFP)
''',
    },
    'es_MX': {
        'desc': 'Estructuras y protocolo de la interfaz de gestión I²C de XFP.',
        'longname': 'módulo enchufable de pequeño formato de 10 gigabits (XFP)',
        'doc': '''
Este decodificador de protocolo decodifica las estructuras y el protocolo de la interfaz de gestión I²C de XFP.

Los módulos XFP incluyen una interfaz I²C que sirve para supervisar y controlar diversos aspectos del módulo. La especificación define un esclavo I²C en la dirección 0x50 (0xa0) que devuelve 128 bytes de una estructura estándar («memoria inferior») y, tras fijar un número de tabla en la memoria inferior, un conjunto de 256 tablas de «memoria superior» que pueden asignarse a distintos subdispositivos del XFP.

En la especificación solo se define una tabla: la tabla 0x01, la predeterminada al arrancar el módulo. Las demás están reservadas para ampliaciones futuras o disponibles para extensiones del fabricante. Este decodificador admite tanto la memoria inferior como la tabla 0x01.

Detalles:
ftp://ftp.seagate.com/sff/INF-8077.PDF (especificación XFP)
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
