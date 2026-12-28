# 세종랩 마이크로비트 V2 펌웨어 (MicroPython)
# 세종랩 플랫폼 '세종랩 마이크로비트' 확장과 시리얼 패널이 사용하는 프로토콜을 구현합니다.
# 통신: USB 시리얼 115200 baud, 명령은 줄바꿈으로 종료, MB_ 접두 명령.
# 응답: SENSOR:<키>:<숫자> / VALUE:<키>:<문자열> / EVENT:<키>:<값>
#
# 설치 방법 (학생용):
#   1. 플랫폼 상단 '펌웨어 업로드'에서 마이크로비트를 골라
#      sejonglab-microbit.hex 파일을 내려받습니다.
#      (MICROBIT 드라이브는 .hex 파일만 받습니다. 이 .py 파일을 그대로
#       복사하면 아무 일도 일어나지 않습니다.)
#   2. 마이크로비트 V2를 USB로 연결하면 MICROBIT 드라이브가 나타납니다.
#   3. 내려받은 .hex 파일을 MICROBIT 드라이브에 복사합니다.
#      노란 불이 깜빡이다 멈추면 설치 완료입니다.
#   4. 플랫폼 '장치 추가'로 마이크로비트 포트를 골라 연결합니다.
#
# 주의: 업로드 모드 프로그램(sejonglab-program.hex)을 MICROBIT 드라이브에
# 복사하면 이 실시간 펌웨어가 그 프로그램으로 교체됩니다. 실시간 모드를
# 다시 쓰려면 sejonglab-microbit.hex를 다시 복사해야 합니다.
#
# 주의:
#   - 이 펌웨어는 마이크로비트 V2 전용입니다. 내장 스피커, 마이크(소리 레벨/감지),
#     로고 터치 센서 같은 V2 기능을 사용합니다.
#   - 스크래치 기본 micro:bit 확장(BLE/Scratch Link, V1 기준)과 달리
#     USB 웹시리얼 실시간 방식으로 연결합니다.
#   - 무선 통신(라디오)은 같은 채널의 다른 마이크로비트와 주고받습니다.
#   - 나침반 보정은 보드 화면 안내를 따라 기울여야 합니다.
#   - 시리얼 출력 블록의 텍스트는 플랫폼 시리얼 수신 패널에 그대로 표시됩니다.

from microbit import *

# USB 시리얼은 uart로 주고받습니다. 마이크로비트 MicroPython에는
# uselect 모듈이 없어서 sys.stdin 폴링 방식은 부팅 즉시 죽습니다.
uart.init(baudrate=115200)


def send(line):
    uart.write(line + '\n')


# 다른 초기화가 실패해도 플랫폼이 펌웨어 생존을 알 수 있게 가장 먼저 알립니다.
send('READY')

import music
import radio

serial_queue = []      # 시리얼 패널 등에서 들어온 일반 텍스트 줄
radio_on = False
brightness = 9
last_button = {'A': False, 'B': False, 'AB': False}
last_touch = {0: False, 1: False, 2: False}
last_gesture = ''
last_logo = False


def get_pin(num):
    pins = {0: pin0, 1: pin1, 2: pin2, 3: pin3, 4: pin4, 5: pin5, 6: pin6,
            7: pin7, 8: pin8, 9: pin9, 10: pin10, 11: pin11, 12: pin12,
            13: pin13, 14: pin14, 15: pin15, 16: pin16, 19: pin19, 20: pin20}
    return pins.get(num, pin0)


def field(parts, index, default=''):
    return parts[index] if index < len(parts) else default


def handle(line):
    global radio_on, brightness
    if not line.startswith('MB_'):
        # 플랫폼 시리얼 패널에서 보낸 일반 텍스트는 시리얼 입력으로 보관
        serial_queue.append(line)
        return
    parts = line.split(':')
    cmd = parts[0]

    if cmd == 'MB_PING':
        # 플랫폼이 연결 직후 실시간 펌웨어가 살아 있는지 확인할 때 씁니다.
        # 업로드 모드 프로그램으로 교체된 보드는 이 응답을 하지 않습니다.
        send('READY')
    elif cmd == 'MB_PIN_MODE':
        pin = get_pin(int(field(parts, 1, '0')))
        mode = field(parts, 2)
        if mode == 'INPUT_PULLUP':
            pin.set_pull(pin.PULL_UP)
        elif mode == 'INPUT_PULLDOWN':
            pin.set_pull(pin.PULL_DOWN)
        elif mode == 'INPUT':
            pin.set_pull(pin.NO_PULL)
        send('OK:MB_PIN_MODE')
    elif cmd == 'MB_DREAD':
        num = int(field(parts, 1, '0'))
        send('SENSOR:MB_DREAD_%d:%d' % (num, get_pin(num).read_digital()))
    elif cmd == 'MB_AREAD':
        num = int(field(parts, 1, '0'))
        send('SENSOR:MB_AREAD_%d:%d' % (num, get_pin(num).read_analog()))
    elif cmd == 'MB_DWRITE':
        get_pin(int(field(parts, 1, '0'))).write_digital(int(field(parts, 2, '0')))
        send('OK:MB_DWRITE')
    elif cmd == 'MB_PWM':
        get_pin(int(field(parts, 1, '0'))).write_analog(int(field(parts, 2, '0')))
        send('OK:MB_PWM')
    elif cmd == 'MB_SERIAL_WRITE':
        # parts: MB_SERIAL_WRITE, 방식, 줄바꿈, 텍스트(콜론 포함 가능)
        text = ':'.join(parts[3:])
        send(text)
    elif cmd == 'MB_SERIAL_AVAIL':
        send('SENSOR:MB_SERIAL_AVAIL:%d' % (1 if serial_queue else 0))
    elif cmd == 'MB_SERIAL_READ':
        send('VALUE:MB_SERIAL_DATA:%s' % (serial_queue.pop(0) if serial_queue else ''))
    elif cmd == 'MB_SERIAL_READ_INT':
        text = serial_queue.pop(0) if serial_queue else '0'
        digits = ''.join(c for c in text if c.isdigit() or c == '-')
        send('SENSOR:MB_SERIAL_INT:%s' % (digits if digits not in ('', '-') else '0'))
    elif cmd == 'MB_SERIAL_BAUD':
        # USB 시리얼 속도는 고정이라 확인 응답만 보냅니다.
        send('OK:MB_SERIAL_BAUD')
    elif cmd == 'MB_MILLIS':
        send('SENSOR:MB_MILLIS:%d' % running_time())
    elif cmd == 'MB_MATRIX_SHOW':
        rows = field(parts, 1).split(',')
        rows = [(row + '00000')[:5] for row in rows[:5]]
        while len(rows) < 5:
            rows.append('00000')
        scaled = [''.join(str(min(9, int(c) * brightness)) if c.isdigit() else '0'
                           for c in row) for row in rows]
        display.show(Image(':'.join(scaled)))
        send('OK:MB_MATRIX_SHOW')
    elif cmd == 'MB_MATRIX_TEXT':
        display.scroll(':'.join(parts[1:]), wait=False, loop=False)
        send('OK:MB_MATRIX_TEXT')
    elif cmd == 'MB_MATRIX_NUMBER':
        value = float(field(parts, 1, '0'))
        text = str(int(value)) if value == int(value) else str(value)
        display.scroll(text, wait=False, loop=False)
        send('OK:MB_MATRIX_NUMBER')
    elif cmd == 'MB_MATRIX_STOP':
        display.clear()
        send('OK:MB_MATRIX_STOP')
    elif cmd == 'MB_MATRIX_PIXEL':
        x = int(field(parts, 1, '0'))
        y = int(field(parts, 2, '0'))
        on = int(field(parts, 3, '1'))
        display.set_pixel(x, y, brightness if on else 0)
        send('OK:MB_MATRIX_PIXEL')
    elif cmd == 'MB_MATRIX_BRIGHT':
        brightness = max(0, min(9, int(field(parts, 1, '9'))))
        send('OK:MB_MATRIX_BRIGHT')
    elif cmd == 'MB_MATRIX_ENABLE':
        if int(field(parts, 1, '1')):
            display.on()
        else:
            display.off()
        send('OK:MB_MATRIX_ENABLE')
    elif cmd == 'MB_MATRIX_CLEAR':
        display.clear()
        send('OK:MB_MATRIX_CLEAR')
    elif cmd == 'MB_MUSIC':
        song = getattr(music, field(parts, 2, 'DADADADUM'), music.DADADADUM)
        wait = field(parts, 3, '0') == '1'
        pin_name = field(parts, 1, 'speaker')
        if pin_name == 'speaker':
            # V2 내장 스피커를 명시적으로 켜고 음량을 확보합니다.
            speaker.on()
            set_volume(255)
            music.play(song, wait=wait)
        else:
            music.play(song, pin=get_pin(int(pin_name)), wait=wait)
        send('OK:MB_MUSIC')
    elif cmd == 'MB_NOTE':
        note = field(parts, 2, 'c3')
        beats = field(parts, 3, '1')
        if '/' in beats:
            num, den = beats.split('/')
            duration = int(num) / int(den)
        else:
            duration = int(beats)
        pin_name = field(parts, 1, 'speaker')
        if pin_name == 'speaker':
            speaker.on()
            set_volume(255)
            music.play(['%s:%s' % (note, duration)], wait=False)
        else:
            music.play(['%s:%s' % (note, duration)],
                       pin=get_pin(int(pin_name)), wait=False)
        send('OK:MB_NOTE')
    elif cmd == 'MB_BPM_CHANGE':
        music.set_tempo(bpm=music.get_tempo()[1] + int(field(parts, 1, '0')))
        send('OK:MB_BPM_CHANGE')
    elif cmd == 'MB_BPM_SET':
        music.set_tempo(bpm=int(field(parts, 1, '120')))
        send('OK:MB_BPM_SET')
    elif cmd == 'MB_VOLUME':
        set_volume(max(0, min(255, int(field(parts, 1, '255')))))
        send('OK:MB_VOLUME')
    elif cmd == 'MB_MUSIC_STOP':
        music.stop()
        send('OK:MB_MUSIC_STOP')
    elif cmd == 'MB_BPM_READ':
        send('SENSOR:MB_BPM:%d' % music.get_tempo()[1])
    elif cmd == 'MB_BUTTON':
        btn = field(parts, 1, 'A')
        if btn == 'AB':
            pressed = button_a.is_pressed() and button_b.is_pressed()
        elif btn == 'A':
            pressed = button_a.is_pressed()
        else:
            pressed = button_b.is_pressed()
        send('SENSOR:MB_BUTTON_%s:%d' % (btn, 1 if pressed else 0))
    elif cmd == 'MB_TOUCH':
        num = int(field(parts, 1, '0'))
        send('SENSOR:MB_TOUCH_P%d:%d' % (num, 1 if get_pin(num).is_touched() else 0))
    elif cmd == 'MB_GESTURE_IS':
        pose = ':'.join(parts[1:])
        send('SENSOR:MB_GESTURE_IS_%s:%d' %
             (pose, 1 if accelerometer.current_gesture() == pose else 0))
    elif cmd == 'MB_LIGHT':
        send('SENSOR:MB_LIGHT:%d' % display.read_light_level())
    elif cmd == 'MB_COMPASS':
        send('SENSOR:MB_COMPASS:%d' % compass.heading())
    elif cmd == 'MB_TEMP':
        send('SENSOR:MB_TEMP:%d' % temperature())
    elif cmd == 'MB_ACCEL':
        axis = field(parts, 1, 'x')
        value = {'x': accelerometer.get_x, 'y': accelerometer.get_y,
                 'z': accelerometer.get_z}.get(axis, accelerometer.get_x)()
        send('SENSOR:MB_ACCEL_%s:%d' % (axis, value))
    elif cmd == 'MB_MAG':
        axis = field(parts, 1, 'x')
        value = {'x': compass.get_x, 'y': compass.get_y,
                 'z': compass.get_z}.get(axis, compass.get_x)()
        # 나노테슬라를 마이크로테슬라로 변환
        send('SENSOR:MB_MAG_%s:%d' % (axis, value // 1000))
    elif cmd == 'MB_COMPASS_CALIBRATE':
        compass.calibrate()
        send('OK:MB_COMPASS_CALIBRATE')
    elif cmd == 'MB_SOUND':
        try:
            level = microphone.sound_level()
        except Exception:
            level = 0
        send('SENSOR:MB_SOUND:%d' % level)
    elif cmd == 'MB_LOGO':
        try:
            touched = pin_logo.is_touched()
        except Exception:
            touched = False
        send('SENSOR:MB_LOGO:%d' % (1 if touched else 0))
    elif cmd == 'MB_RADIO_GROUP':
        radio.config(group=int(field(parts, 1, '7')))
        send('OK:MB_RADIO_GROUP')
    elif cmd == 'MB_RADIO_ON':
        radio_on = field(parts, 1, '1') == '1'
        if radio_on:
            radio.on()
        else:
            radio.off()
        send('OK:MB_RADIO_ON')
    elif cmd == 'MB_RADIO_SEND':
        if not radio_on:
            radio.on()
            radio_on = True
        radio.send(':'.join(parts[1:]))
        send('OK:MB_RADIO_SEND')
    else:
        send('UNKNOWN:' + line)


def poll_events():
    global last_gesture, last_logo
    states = {'A': button_a.is_pressed(), 'B': button_b.is_pressed()}
    states['AB'] = states['A'] and states['B']
    for name in ('A', 'B', 'AB'):
        pressed = states[name]
        if pressed != last_button[name]:
            last_button[name] = pressed
            send('EVENT:MB_BUTTON_%s:%d' % (name, 1 if pressed else 0))
    for num in (0, 1, 2):
        touched = get_pin(num).is_touched()
        if touched != last_touch[num]:
            last_touch[num] = touched
            send('EVENT:MB_TOUCH_P%d:%d' % (num, 1 if touched else 0))
    gesture = accelerometer.current_gesture()
    if gesture and gesture != last_gesture:
        last_gesture = gesture
        send('EVENT:MB_GESTURE:%s' % gesture)
    try:
        logo = pin_logo.is_touched()
    except Exception:
        logo = False
    if logo != last_logo:
        last_logo = logo
        send('EVENT:MB_LOGO:%d' % (1 if logo else 0))
    try:
        event = microphone.current_event()
        if event == SoundEvent.LOUD:
            send('EVENT:MB_SOUND_EVENT:loud')
        elif event == SoundEvent.QUIET:
            send('EVENT:MB_SOUND_EVENT:quiet')
    except Exception:
        pass
    if radio_on:
        message = radio.receive()
        if message:
            send('EVENT:MB_RADIO:%s' % message)


try:
    speaker.on()
    set_volume(255)
except Exception:
    pass
send('READY')
buffer = b''
while True:
    # 들어온 바이트를 한 번에 모두 읽어 줄 단위로 명령을 처리한 뒤
    # 이벤트를 폴링합니다. uart 수신 버퍼가 64바이트뿐이라 자주 읽어야
    # 긴 명령이 유실되지 않습니다.
    try:
        if uart.any():
            data = uart.read()
            if data:
                buffer += data
                while b'\n' in buffer:
                    raw, buffer = buffer.split(b'\n', 1)
                    raw = raw.strip()
                    if not raw:
                        continue
                    try:
                        line = raw.decode('utf-8')
                    except Exception:
                        continue
                    try:
                        handle(line)
                    except Exception as error:
                        # 명령 하나의 오류로 펌웨어 전체가 멈추지 않게 합니다.
                        send('ERROR:%s' % error)
    except Exception:
        pass
    try:
        poll_events()
    except Exception:
        pass
    sleep(20)
