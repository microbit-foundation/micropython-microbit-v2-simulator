from microbit import *

while True:
    print(microphone.sound_level(), microphone.sound_level_db())
    sleep(500)
