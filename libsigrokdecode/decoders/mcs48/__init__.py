##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 fenugrec <fenugrec@users.sourceforge.net>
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
        'desc': 'Intel MCS-48 external memory access protocol.',
        'longname': 'Intel MCS-48',
        'doc': '''
This protocol decoder de-multiplexes Intel MCS-48 (8039, 8048, etc.) external
program memory accesses.

This requires 14 channels: 8 for D0-D7 (data and lower 8 bits of address),
4 for A8-A11 (output on port P2), ALE and PSEN.

An optional A12 is supported, which may be an arbitrary I/O pin driven by
software (use case is dumping ROM of an HP 3478A).
''',
    },
    'zh_CN': {
        'desc': 'Intel MCS-48 外部存储器访问协议。',
        'doc': '''
本协议解码器用于解复用 Intel MCS-48（8039、8048 等）的外部程序存储器访问。

这需要 14 个通道：8 个用于 D0–D7（数据与地址低 8 位），4 个用于 A8–A11（由 P2 口输出），以及 ALE 与 PSEN。

另外支持可选的 A12，它可以是任意一根由软件驱动的 I/O 引脚（使用场景为读取 HP 3478A 的 ROM）。
''',
    },
    'de_DE': {
        'desc': 'Protokoll für externe Speicherzugriffe des Intel MCS-48.',
        'doc': '''
Dieser Protokoll-Decoder demultiplext die Zugriffe auf den externen Programmspeicher des Intel MCS-48 (8039, 8048 usw.).

Dafür sind 14 Kanäle erforderlich: 8 für D0–D7 (Daten und die unteren 8 Adressbits), 4 für A8–A11 (Ausgabe über Port P2) sowie ALE und PSEN.

Optional wird A12 unterstützt, das ein beliebiger softwaregesteuerter I/O-Pin sein kann (Anwendungsfall: Auslesen des ROM eines HP 3478A).
''',
    },
    'ru_RU': {
        'desc': 'Протокол доступа к внешней памяти Intel MCS-48.',
        'doc': '''
Этот декодер протокола демультиплексирует обращения к внешней памяти программ Intel MCS-48 (8039, 8048 и других).

Для этого требуется 14 каналов: 8 для D0–D7 (данные и младшие 8 бит адреса), 4 для A8–A11 (вывод через порт P2), а также ALE и PSEN.

Дополнительно поддерживается A12 — это может быть любой вывод ввода-вывода, управляемый программно (пример применения — чтение ROM в HP 3478A).
''',
    },
    'es_MX': {
        'desc': 'Protocolo de acceso a memoria externa Intel MCS-48.',
        'doc': '''
Este decodificador de protocolo demultiplexa los accesos a la memoria de programa externa del Intel MCS-48 (8039, 8048, etc.).

Para ello se necesitan 14 canales: 8 para D0–D7 (datos y los 8 bits bajos de la dirección), 4 para A8–A11 (salida por el puerto P2) y ALE y PSEN.

Opcionalmente se admite A12, que puede ser cualquier pin de E/S controlado por software (caso de uso: volcar la ROM de un HP 3478A).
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
