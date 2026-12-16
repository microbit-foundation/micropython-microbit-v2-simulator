from microbit import *

while True:
    if microphone.was_event(SoundEvent.CLAP):
        display.show(Image.HEART)
        sleep(500)
        display.clear()
    sleep(100)
