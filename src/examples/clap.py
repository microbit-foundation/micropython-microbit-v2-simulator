from microbit import *

while True:
    if microphone.was_event(SoundEvent.CLAP):
        print("clap")
        display.show(Image.HEART)
        sleep(500)
        display.clear()
    sleep(100)
