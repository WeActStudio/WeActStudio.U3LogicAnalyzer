##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2011 Gareth McMullin <gareth@blacksphere.co.nz>
## Copyright (C) 2012-2014 Uwe Hermann <uwe@hermann-uwe.de>
## Copyright (C) 2022 DreamSourceLab <support@dreamsourcelab.com>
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

'''
This is a template decoder. It generates a fixed sequence of
annotations so that a new decoder has something to run against while it is
being written, and it shows the shape a decoder module takes.
'''

##
## The panel shows the module docstring and the short description of the
## Decoder class as they are, so the language has to be put into place here.
## set_language() is what the frontend calls when the user changes language;
## the module also calls it once with the language the frontend started with.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Template for writing a protocol decoder.',
        'longname': 'Example decoder',
        'doc': '''This is a template decoder. It generates a fixed sequence of
annotations so that a new decoder has something to run against while it is
being written, and it shows the shape a decoder module takes.''',
    },
    'zh_CN': {
        'desc': '编写协议解码器的模板。',
        'longname': '示例解码器',
        'doc': '''这是一个模板解码器。它输出一段固定的注解序列，让新写的解码器在
开发过程中有个可对照的运行结果，同时也展示了解码器模块的基本结构。''',
    },
    'de_DE': {
        'desc': 'Vorlage zum Schreiben eines Protokolldecoders.',
        'longname': 'Beispiel-Decoder',
        'doc': '''Dies ist ein Vorlagen-Decoder. Er erzeugt eine feste Folge von
Annotationen, damit ein neuer Decoder während der Entwicklung etwas zum
Ausführen hat, und zeigt den Aufbau eines Decoder-Moduls.''',
    },
    'es_MX': {
        'desc': 'Plantilla para escribir un decodificador de protocolo.',
        'longname': 'Decodificador de ejemplo',
        'doc': '''Este es un decodificador de plantilla. Genera una secuencia fija de
anotaciones para que un decodificador nuevo tenga contra qué ejecutarse
mientras se escribe, y muestra la estructura de un módulo decodificador.''',
    },
    'ru_RU': {
        'desc': 'Шаблон для написания декодера протокола.',
        'longname': 'Пример декодера',
        'doc': '''Это декодер-шаблон. Он выдаёт фиксированную последовательность
аннотаций, чтобы у нового декодера было с чем сверяться во время разработки,
и показывает структуру модуля декодера.''',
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
