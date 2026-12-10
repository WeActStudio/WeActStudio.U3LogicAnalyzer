##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Stephan Thiele <stephan.thiele@mailbox.org>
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
        'desc': 'Automotive network communications protocol.',
        'longname': 'FlexRay',
        'doc': '''
FlexRay is a fast, deterministic and fault-tolerant fieldbus system
which is used in cars in high security related areas like X-by-Wire.

It is the result of the FlexRay consortium which consisted of BMW,
Daimler, Motorola (today Freescale) and Philips, with the goal of
working out a common standard automotive bus system.

This decoder assumes that at least one channel of a logic level RX line
of a transceiver is sampled (e.g. NXP TJA1080).
''',
    },
    'zh_CN': {
        'desc': '车载网络通信协议。',
        'doc': '''
FlexRay 是一种快速、确定性且容错的现场总线系统，用于汽车中安全要求较高的领域，例如线控系统（X-by-Wire）。

它由 FlexRay 联盟制定，联盟成员包括 BMW、Daimler、Motorola（今 Freescale）与 Philips，目标是制定统一的汽车总线系统标准。

本解码器假定至少采样了收发器逻辑电平 RX 线中的一路通道（例如 NXP TJA1080）。
''',
    },
    'de_DE': {
        'desc': 'Kommunikationsprotokoll für automobile Netzwerke.',
        'doc': '''
FlexRay ist ein schnelles, deterministisches und fehlertolerantes Feldbussystem, das im Automobil in sicherheitskritischen Bereichen wie X-by-Wire eingesetzt wird.

Es entstand aus dem FlexRay-Konsortium von BMW, Daimler, Motorola (heute Freescale) und Philips mit dem Ziel, ein gemeinsames Standard-Bussystem für Fahrzeuge zu schaffen.

Dieser Decoder geht davon aus, dass mindestens ein Kanal einer RX-Leitung mit Logikpegel eines Transceivers abgetastet wird (z. B. NXP TJA1080).
''',
    },
    'ru_RU': {
        'desc': 'Протокол связи бортовых автомобильных сетей.',
        'doc': '''
FlexRay — быстрая, детерминированная и отказоустойчивая полевая шина, применяемая в автомобилях в областях, связанных с повышенной безопасностью, например в системах X-by-Wire.

Она создана консорциумом FlexRay, в который входили BMW, Daimler, Motorola (сегодня Freescale) и Philips, с целью выработать единый стандарт автомобильной шины.

Этот декодер предполагает, что опрашивается хотя бы один канал линии RX с логическими уровнями трансивера (например, NXP TJA1080).
''',
    },
    'es_MX': {
        'desc': 'Protocolo de comunicaciones para redes de automoción.',
        'doc': '''
FlexRay es un sistema de bus de campo rápido, determinista y tolerante a fallos que se emplea en el automóvil en ámbitos relacionados con la seguridad, como X-by-Wire.

Es fruto del consorcio FlexRay, formado por BMW, Daimler, Motorola (hoy Freescale) y Philips, con el objetivo de definir un sistema de bus común para automoción.

Este decodificador supone que se muestrea al menos un canal de una línea RX con niveles lógicos de un transceptor (por ejemplo, NXP TJA1080).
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
