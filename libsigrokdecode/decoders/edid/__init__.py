##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Bert Vermeulen <bert@biot.com>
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
        'desc': 'Data structure describing display device capabilities.',
        'longname': 'Extended Display Identification Data',
        'doc': '''
Extended Display Identification Data (EDID) 1.3 structure decoder.

The three-character vendor ID as specified in the EDID standard refers to
a Plug and Play ID (PNPID). The list of PNPID assignments is done by Microsoft.

The 'pnpids.txt' file included with this protocol decoder is derived from
the list of assignments downloadable from that page. It was retrieved in
January 2012.

Details:
https://en.wikipedia.org/wiki/Extended_display_identification_data
http://msdn.microsoft.com/en-us/windows/hardware/gg463195
''',
    },
    'zh_CN': {
        'desc': '描述显示设备能力的数据结构。',
        'longname': '扩展显示标识数据',
        'doc': '''
扩展显示标识数据（EDID）1.3 结构解码器。

EDID 标准中规定的三字符厂商 ID 对应一个即插即用 ID（PNPID）。PNPID 的分配清单由 Microsoft 维护。

本协议解码器附带的 'pnpids.txt' 文件由该页面提供的分配清单生成，取得时间为 2012 年 1 月。

详情：
https://en.wikipedia.org/wiki/Extended_display_identification_data
http://msdn.microsoft.com/en-us/windows/hardware/gg463195
''',
    },
    'de_DE': {
        'desc': 'Datenstruktur zur Beschreibung der Fähigkeiten eines Anzeigegeräts.',
        'longname': 'Extended Display Identification Data',
        'doc': '''
Dekoder für die Struktur Extended Display Identification Data (EDID) 1.3.

Die im EDID-Standard festgelegte dreistellige Hersteller-ID verweist auf eine Plug-and-Play-ID (PNPID). Die Liste der PNPID-Zuweisungen wird von Microsoft geführt.

Die mit diesem Protokoll-Decoder ausgelieferte Datei 'pnpids.txt' stammt aus der auf dieser Seite abrufbaren Zuweisungsliste. Sie wurde im Januar 2012 abgerufen.

Details:
https://en.wikipedia.org/wiki/Extended_display_identification_data
http://msdn.microsoft.com/en-us/windows/hardware/gg463195
''',
    },
    'ru_RU': {
        'desc': 'Структура данных, описывающая возможности устройства отображения.',
        'longname': 'расширенные данные идентификации дисплея',
        'doc': '''
Декодер структуры Extended Display Identification Data (EDID) версии 1.3.

Трёхсимвольный идентификатор производителя, определённый стандартом EDID, соответствует идентификатору Plug and Play (PNPID). Список назначений PNPID ведёт Microsoft.

Файл 'pnpids.txt', поставляемый с этим декодером протокола, получен из списка назначений, доступного на этой странице. Он был получен в январе 2012 года.

Подробности:
https://en.wikipedia.org/wiki/Extended_display_identification_data
http://msdn.microsoft.com/en-us/windows/hardware/gg463195
''',
    },
    'es_MX': {
        'desc': 'Estructura de datos que describe las capacidades de un dispositivo de visualización.',
        'longname': 'datos de identificación extendida de pantalla',
        'doc': '''
Decodificador de la estructura Extended Display Identification Data (EDID) 1.3.

El identificador de fabricante de tres caracteres especificado en el estándar EDID corresponde a un identificador Plug and Play (PNPID). Microsoft mantiene la lista de asignaciones de PNPID.

El archivo 'pnpids.txt' incluido con este decodificador de protocolo se deriva de la lista de asignaciones descargable desde esa página. Se obtuvo en enero de 2012.

Detalles:
https://en.wikipedia.org/wiki/Extended_display_identification_data
http://msdn.microsoft.com/en-us/windows/hardware/gg463195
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
