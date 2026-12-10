##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Comlab AG
## Copyright (C) 2020 Gerhard Sittig <gerhard.sittig@gmx.net>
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
        'desc': 'Interpret bit patterns as different kinds of numbers (integer, float, enum).',
        'longname': 'Interpret bit patters as numbers or state enums',
        'doc': '''
This protocol decoder takes a set of logic input signals, and interprets
their bit pattern according to user specifications as different kinds of
numbers, or an enumeration of e.g. machine states.

Supported formats are: signed and unsigned integers, fixed point numbers,
IEEE754 floating point numbers, and number to text mapping controlled by
external data files. (Support for half precision floats depends on the
Python runtime, and may not universally be available.)

User provided text mapping files can either use the JSON format:
  {"one": 1, "two": 2, "four": 4}
or the Python programming language:
  enumtext = { 1: "one", 2: "two", 3: "three", }

In addition to all enum values on one row (sequential presentation of
the data), a limited number of enum values also are shown in tabular
presentation, which can help visualize state machines or task switches.
''',
    },
    'zh_CN': {
        'desc': '将位模式解释为不同类型的数值（整数、浮点数、枚举）。',
        'longname': '将位模式解释为数值或状态枚举',
        'doc': '''
本协议解码器接收一组逻辑输入信号，并按照用户的设定把它们的位模式解释为不同类型的数值，或解释为例如机器状态的枚举。

支持的格式有：有符号与无符号整数、定点数、IEEE754 浮点数，以及由外部数据文件控制的数值到文本映射。（是否支持半精度浮点数取决于 Python 运行时，未必普遍可用。）

用户提供的文本映射文件可以使用 JSON 格式：
  {"one": 1, "two": 2, "four": 4}
也可以使用 Python 语言：
  enumtext = { 1: "one", 2: "two", 3: "three", }

除在一行中列出全部枚举值（数据的顺序呈现）之外，数量有限的枚举值还会以表格形式显示，有助于观察状态机或任务切换。
''',
    },
    'de_DE': {
        'desc': 'Interpretiert Bitmuster als verschiedene Zahlentypen (Ganzzahl, Gleitkomma, Enum).',
        'longname': 'Bitmuster als Zahlen oder Zustands-Enums interpretieren',
        'doc': '''
Dieser Protokoll-Decoder nimmt eine Gruppe logischer Eingangssignale und interpretiert deren Bitmuster nach Vorgabe des Benutzers als verschiedene Zahlentypen oder als Aufzählung etwa von Maschinenzuständen.

Unterstützt werden: vorzeichenbehaftete und vorzeichenlose Ganzzahlen, Festkommazahlen, Gleitkommazahlen nach IEEE754 sowie eine durch externe Datendateien gesteuerte Zuordnung von Zahlen zu Texten. (Die Unterstützung halber Genauigkeit hängt von der Python-Laufzeit ab und ist nicht überall verfügbar.)

Vom Benutzer bereitgestellte Textzuordnungsdateien können entweder im JSON-Format vorliegen:
  {"one": 1, "two": 2, "four": 4}
oder in der Programmiersprache Python:
  enumtext = { 1: "one", 2: "two", 3: "three", }

Neben allen Enumerationswerten in einer Zeile (sequentielle Darstellung der Daten) wird eine begrenzte Anzahl von Enumerationswerten auch tabellarisch angezeigt, was Zustandsautomaten oder Aufgabenwechsel anschaulich macht.
''',
    },
    'ru_RU': {
        'desc': 'Интерпретация битовых шаблонов как чисел разных типов (целых, с плавающей точкой, перечислений).',
        'longname': 'интерпретация битовых шаблонов как чисел или перечислений состояний',
        'doc': '''
Этот декодер протокола принимает набор логических входных сигналов и по заданию пользователя интерпретирует их битовый шаблон как числа разных типов либо как перечисление, например состояний машины.

Поддерживаются форматы: целые числа со знаком и без знака, числа с фиксированной точкой, числа с плавающей точкой IEEE754, а также сопоставление чисел тексту, управляемое внешними файлами данных. (Поддержка чисел половинной точности зависит от среды выполнения Python и доступна не везде.)

Предоставленные пользователем файлы сопоставления текста могут быть в формате JSON:
  {"one": 1, "two": 2, "four": 4}
либо на языке Python:
  enumtext = { 1: "one", 2: "two", 3: "three", }

Помимо вывода всех значений перечисления в одной строке (последовательное представление данных), ограниченное число значений выводится также в табличном виде, что помогает наблюдать конечные автоматы или переключения задач.
''',
    },
    'es_MX': {
        'desc': 'Interpreta patrones de bits como distintos tipos de número (entero, coma flotante, enumeración).',
        'longname': 'interpretación de patrones de bits como números o enumeraciones de estado',
        'doc': '''
Este decodificador de protocolo toma un conjunto de señales lógicas de entrada e interpreta su patrón de bits, según lo indique el usuario, como distintos tipos de número o como una enumeración de, por ejemplo, estados de máquina.

Los formatos admitidos son: enteros con y sin signo, números en coma fija, números en coma flotante IEEE754 y una correspondencia de número a texto controlada por archivos de datos externos. (La compatibilidad con flotantes de media precisión depende del entorno de ejecución de Python y puede no estar disponible en todos los casos.)

Los archivos de correspondencia de texto que aporte el usuario pueden usar el formato JSON:
  {"one": 1, "two": 2, "four": 4}
o el lenguaje Python:
  enumtext = { 1: "one", 2: "two", 3: "three", }

Además de mostrar todos los valores de enumeración en una fila (presentación secuencial de los datos), un número limitado de valores se muestra también en forma de tabla, lo que ayuda a visualizar máquinas de estados o cambios de tarea.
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
