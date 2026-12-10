##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Bert Vermeulen <bert@biot.com>
##
## This program is free software; you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation; either version 3 of the License, or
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
        'desc': 'Filter out addresses/directions in an I²C stream.',
        'longname': 'I²C filter',
        'doc': '''
This is a generic I²C filtering protocol decoder.

It takes input from the I²C protocol decoder and removes all traffic
except that from/to the specified slave address and/or direction.

It then outputs the filtered data again as OUTPUT_PROTO of type/format 'i2c'
(up the protocol decoder stack). No annotations are output.

The I²C slave address to filter out should be passed in as an option
'address', as an integer. A specific read or write operation can be selected
with the 'direction' option, which should be 'read', 'write', or 'both'.

Both of these are optional; if no options are specified the entire payload
of the I²C session will be output.
''',
    },
    'zh_CN': {
        'desc': '过滤 I²C 数据流中的地址与方向。',
        'longname': 'I²C 过滤器',
        'doc': '''
这是一个通用的 I²C 过滤协议解码器。

它以 I²C 协议解码器的输出为输入，只保留发往指定从机地址和／或指定方向的通信，其余全部滤除。

随后它把过滤后的数据以 OUTPUT_PROTO 形式重新输出，类型／格式为 'i2c'（沿协议解码器栈向上传递）。不输出任何注释。

需要滤除的 I²C 从机地址通过「address」选项以整数形式传入。可以用「direction」选项指定读操作或写操作，取值为 'read'、'write' 或 'both'。

这两个选项都是可选的；若不指定任何选项，则输出 I²C 会话的全部有效载荷。
''',
    },
    'de_DE': {
        'desc': 'Filtert Adressen und Richtungen in einem I²C-Strom heraus.',
        'longname': 'I²C-Filter',
        'doc': '''
Dies ist ein allgemeiner I²C-Filter-Protokoll-Decoder.

Er nimmt die Ausgabe des I²C-Protokoll-Decoders entgegen und entfernt den gesamten Verkehr außer dem zu bzw. von der angegebenen Slave-Adresse und/oder Richtung.

Anschließend gibt er die gefilterten Daten wieder als OUTPUT_PROTO vom Typ bzw. Format 'i2c' aus (weiter oben im Decoder-Stack). Anmerkungen werden nicht ausgegeben.

Die herauszufilternde I²C-Slave-Adresse wird als Ganzzahl über die Option 'address' übergeben. Eine bestimmte Lese- oder Schreiboperation lässt sich mit der Option 'direction' wählen; zulässig sind 'read', 'write' oder 'both'.

Beide Angaben sind optional; werden keine Optionen gesetzt, wird die gesamte Nutzlast der I²C-Sitzung ausgegeben.
''',
    },
    'ru_RU': {
        'desc': 'Фильтрация адресов и направлений в потоке I²C.',
        'longname': 'фильтр I²C',
        'doc': '''
Это универсальный декодер протокола фильтрации I²C.

Он принимает данные от декодера протокола I²C и удаляет весь обмен, кроме обмена с указанным адресом ведомого и/или в указанном направлении.

Затем отфильтрованные данные снова выдаются как OUTPUT_PROTO типа 'i2c' (вверх по стеку декодеров). Аннотации не выдаются.

Адрес ведомого I²C для фильтрации передаётся параметром «address» в виде целого числа. Конкретную операцию чтения или записи можно выбрать параметром «direction» со значениями 'read', 'write' или 'both'.

Оба параметра необязательны; если параметры не заданы, выдаётся вся полезная нагрузка сеанса I²C.
''',
    },
    'es_MX': {
        'desc': 'Filtra direcciones y sentidos en un flujo I²C.',
        'longname': 'filtro I²C',
        'doc': '''
Este es un decodificador de protocolo genérico de filtrado de I²C.

Toma la entrada del decodificador de protocolo I²C y elimina todo el tráfico salvo el dirigido a la dirección de esclavo indicada o procedente de ella, y/o en el sentido indicado.

Después vuelve a entregar los datos filtrados como OUTPUT_PROTO de tipo o formato 'i2c' (hacia arriba en la pila de decodificadores). No emite anotaciones.

La dirección de esclavo I²C que se quiere filtrar se pasa como entero en la opción «address». Una operación concreta de lectura o escritura se puede seleccionar con la opción «direction», que debe ser 'read', 'write' o 'both'.

Ambas opciones son opcionales; si no se indica ninguna, se entrega toda la carga útil de la sesión I²C.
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
