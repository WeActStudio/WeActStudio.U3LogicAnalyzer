##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Daniel Elstner <daniel.kitta@gmail.com>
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
        'desc': 'Zilog Z80 microprocessor disassembly.',
        'longname': 'Zilog Z80 CPU',
        'doc': '''
The Zilog Z80 is an 8-bit microprocessor compatible with the Intel 8080.

In addition to the 8-bit data bus, this decoder requires the input signals
/M1 (machine cycle), /RD (read) and /WR (write) to do its work. An explicit
clock signal is not required. However, the Z80 CPU clock may be used as
sampling clock, if applicable.

Notes on the Z80 opcode format and descriptions of both documented and
"undocumented" opcodes are available here:

Details:
http://www.z80.info/decoding.htm
http://clrhome.org/table/
''',
    },
    'zh_CN': {
        'desc': 'Zilog Z80 微处理器反汇编。',
        'doc': '''
Zilog Z80 是一款与 Intel 8080 兼容的 8 位微处理器。

除 8 位数据总线外，本解码器还需要输入 /M1（机器周期）、/RD（读）与 /WR（写）信号才能工作。不需要显式的时钟信号。但在适用时可以把 Z80 的 CPU 时钟用作采样时钟。

关于 Z80 操作码格式的说明，以及已记录与「未记录」操作码的描述，可参见：

详情：
http://www.z80.info/decoding.htm
http://clrhome.org/table/
''',
    },
    'de_DE': {
        'desc': 'Disassemblierung des Mikroprozessors Zilog Z80.',
        'doc': '''
Der Zilog Z80 ist ein 8-Bit-Mikroprozessor, der zum Intel 8080 kompatibel ist.

Neben dem 8-Bit-Datenbus benötigt dieser Decoder die Eingangssignale /M1 (Maschinenzyklus), /RD (Lesen) und /WR (Schreiben). Ein eigenes Taktsignal ist nicht erforderlich. Der CPU-Takt des Z80 kann jedoch, falls verfügbar, als Abtasttakt dienen.

Hinweise zum Opcode-Format des Z80 sowie Beschreibungen sowohl dokumentierter als auch "undokumentierter" Opcodes finden sich hier:

Details:
http://www.z80.info/decoding.htm
http://clrhome.org/table/
''',
    },
    'ru_RU': {
        'desc': 'Дизассемблирование микропроцессора Zilog Z80.',
        'doc': '''
Zilog Z80 — 8-битный микропроцессор, совместимый с Intel 8080.

Помимо 8-битной шины данных, этому декодеру для работы нужны входные сигналы /M1 (машинный цикл), /RD (чтение) и /WR (запись). Отдельный тактовый сигнал не требуется. Однако тактовый сигнал ЦП Z80 при наличии можно использовать как тактовый сигнал дискретизации.

Сведения о формате кодов операций Z80, а также описания как документированных, так и «недокументированных» кодов операций приведены здесь:

Подробности:
http://www.z80.info/decoding.htm
http://clrhome.org/table/
''',
    },
    'es_MX': {
        'desc': 'Desensamblado del microprocesador Zilog Z80.',
        'doc': '''
El Zilog Z80 es un microprocesador de 8 bits compatible con el Intel 8080.

Además del bus de datos de 8 bits, este decodificador necesita las señales de entrada /M1 (ciclo de máquina), /RD (lectura) y /WR (escritura) para funcionar. No se requiere una señal de reloj explícita. No obstante, el reloj de la CPU Z80 puede usarse como reloj de muestreo cuando proceda.

Hay notas sobre el formato de los códigos de operación del Z80 y descripciones tanto de los documentados como de los «no documentados» aquí:

Detalles:
http://www.z80.info/decoding.htm
http://clrhome.org/table/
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
