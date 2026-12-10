##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Petteri Aimonen <jpa@sigrok.mail.kapsi.fi>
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
        'desc': 'Absolute position and movement speed from step/dir.',
        'longname': 'Stepper motor position / speed',
        'doc': '''
This PD decodes the stepper motor controller signals (step / dir) and
shows the step speed and absolute position of the stepper motor.
''',
    },
    'zh_CN': {
        'desc': '由 step/dir 信号得出绝对位置与运动速度。',
        'longname': '步进电机位置与速度',
        'doc': '''
本协议解码器解码步进电机控制器的信号（step / dir），显示步进电机的步进速度与绝对位置。
''',
    },
    'de_DE': {
        'desc': 'Absolute Position und Bewegungsgeschwindigkeit aus Step-/Dir-Signalen.',
        'longname': 'Schrittmotorposition und -geschwindigkeit',
        'doc': '''
Dieser Protokoll-Decoder dekodiert die Signale eines Schrittmotor-Controllers (Step / Dir) und zeigt die Schrittrate sowie die absolute Position des Schrittmotors an.
''',
    },
    'ru_RU': {
        'desc': 'Абсолютное положение и скорость движения по сигналам step/dir.',
        'longname': 'положение и скорость шагового двигателя',
        'doc': '''
Этот декодер протокола декодирует сигналы контроллера шагового двигателя (step / dir) и показывает скорость шагов и абсолютное положение шагового двигателя.
''',
    },
    'es_MX': {
        'desc': 'Posición absoluta y velocidad de movimiento a partir de step/dir.',
        'longname': 'posición y velocidad de motor paso a paso',
        'doc': '''
Este decodificador de protocolo decodifica las señales del controlador de un motor paso a paso (step / dir) y muestra la velocidad de paso y la posición absoluta del motor.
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
