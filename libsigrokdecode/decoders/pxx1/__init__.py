##
## Created by VBKesha
## FrSky R9M PXX1 Decoder

'''
PXX1 is the modulation used by the FrSky R9M radio module.

A frame starts with a 0x7E header byte and runs to a stop state. Inside it
carry the model id, type, range-check and fail-safe flags, the country code,
the bind flag, the channel block with the stick and switch positions, the
telemetry flag, the external-antenna flag and a CRC.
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
        'desc': 'FrSky PXX1 (R9M) protocol.',
        'longname': 'FrSky PXX1 modulation',
        'doc': '''PXX1 is the modulation used by the FrSky R9M radio module.

A frame starts with a 0x7E header byte and runs to a stop state. Inside it
carry the model id, type, range-check and fail-safe flags, the country code,
the bind flag, the channel block with the stick and switch positions, the
telemetry flag, the external-antenna flag and a CRC.''',
    },
    'zh_CN': {
        'desc': 'FrSky PXX1（R9M）协议。',
        'longname': 'FrSky PXX1 调制',
        'doc': '''PXX1 是 FrSky R9M 射频模块使用的调制方式。

一帧以 0x7E 帧头开始，到停止状态结束。帧内依次承载型号 ID、类型、
量程检查与失控保护标志、国家码、对码标志、通道数据块（含摇杆与开关
位置）、回传标志、外置天线标志以及 CRC。''',
    },
    'de_DE': {
        'desc': 'FrSky-PXX1-(R9M-)Protokoll.',
        'longname': 'FrSky PXX1-Modulation',
        'doc': '''PXX1 ist die Modulation des FrSky-Funkmoduls R9M.

Ein Frame beginnt mit dem Header-Byte 0x7E und läuft bis zum Stoppzustand.
Darinnen folgen Modell-ID, Typ, Range-Check- und Failsafe-Flags, Ländercode,
Bind-Flag, der Kanalsblock mit Geber- und Schalterstellungen, das
Telemetrie-Flag, das Flag für die externe Antenne und eine CRC.''',
    },
    'es_MX': {
        'desc': 'Protocolo FrSky PXX1 (R9M).',
        'longname': 'Modulación FrSky PXX1',
        'doc': '''PXX1 es la modulación que usa el módulo de radio FrSky R9M.

Una trama comienza con el byte de cabecera 0x7E y termina en el estado de
parada. Dentro lleva el identificador de modelo, el tipo, los indicadores de
verificación de alcance y de failsafe, el código de país, el indicador de
enlace, el bloque de canales con las posiciones de sticks e interruptores, el
indicador de telemetría, el de antena externa y un CRC.''',
    },
    'ru_RU': {
        'desc': 'Протокол FrSky PXX1 (R9M).',
        'longname': 'Модуляция FrSky PXX1',
        'doc': '''PXX1 — вид модуляции, используемый радиомодулем FrSky R9M.

Кадр начинается с байта заголовка 0x7E и заканчивается состоянием останова.
Внутри последовательно идут идентификатор модели, тип, флаги проверки
дальности и failsafe, код страны, флаг привязки, блок каналов с положениями
стиков и переключателей, флаг телеметрии, флаг внешней антенны и CRC.''',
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
