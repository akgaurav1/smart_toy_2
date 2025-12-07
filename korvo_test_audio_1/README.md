# ESP32-S3-Korvo-2 Wake Word Detection Project

This project demonstrates wake word detection on the ESP32-S3-Korvo-2 development board using ESP-ADF and ESP-SR.

## Target Wake Phrase

**"Hi ESP"**

This project uses the pre-trained `wn9_hiesp` wake word model from ESP-ADF. Simply say "Hi ESP" to trigger wake word detection.

## Hardware Requirements

- ESP32-S3-Korvo-2 v3.0 development board
- Microphone array (built into Korvo-2)
- USB cable for programming and power

## Environment Setup

### Prerequisites

1. **ESP-IDF v5.5.1** installed at `~/esp/esp-idf`
2. **ESP-ADF v2.7** installed at `~/esp/esp-adf`
3. Environment variables set:
   ```bash
   export IDF_PATH=~/esp/esp-idf
   export ADF_PATH=~/esp/esp-adf
   ```

### Setting Up Environment

```bash
# Set ESP-IDF path
export IDF_PATH=~/esp/esp-idf
. $IDF_PATH/export.sh

# Set ESP-ADF path
export ADF_PATH=~/esp/esp-adf
```

## Build and Flash

### 1. Set Target

```bash
idf.py set-target esp32s3
```

### 2. Reconfigure (IMPORTANT)

**You must reconfigure the project** to apply the FreeRTOS backward compatibility setting:

```bash
idf.py reconfigure
```

This applies settings from `sdkconfig.defaults`, including `CONFIG_FREERTOS_ENABLE_BACKWARD_COMPATIBILITY=y` which is required for ESP-ADF compatibility with ESP-IDF v5.x.

Verify the config is set:
```bash
grep FREERTOS_ENABLE_BACKWARD_COMPATIBILITY sdkconfig
```

You should see: `CONFIG_FREERTOS_ENABLE_BACKWARD_COMPATIBILITY=y`

### 3. Configure (Optional)

```bash
idf.py menuconfig
```

Key configurations:
- **Audio HAL** → Select `ESP32-S3-Korvo-2 v3.0`
- **ESP Speech Recognition** → Wake word model is set to `wn9_hiesp` (Hi ESP)
- **Audio Recorder** → Configure microphone number (default: 2)

### 4. Build

```bash
idf.py build
```

### 5. Flash Model Data

Before flashing the application, you need to flash the model data to the `model` partition:

```bash
# The model data will be automatically flashed if using MODEL_IN_FLASH
# Make sure the model partition size in partitions.csv is sufficient
```

### 6. Flash Application

```bash
idf.py -p PORT flash
```

Replace `PORT` with your board's serial port (e.g., `/dev/ttyUSB0` or `COM3`).

### 7. Monitor

```bash
idf.py -p PORT monitor
```

To exit the monitor, type `Ctrl-]`.

## Project Structure

```
korvo_test_audio_1/
├── CMakeLists.txt          # Main CMake configuration
├── sdkconfig.defaults      # Default SDK configuration
├── partitions.csv          # Partition table
├── README.md               # This file
└── main/
    ├── CMakeLists.txt      # Main component CMake
    └── main.c              # Application code
```

## How It Works

1. **Audio Pipeline**: 
   - Microphone → Codec → I2S → Resample (48kHz → 16kHz) → Raw Stream

2. **Wake Word Detection**:
   - Audio Front-End (AFE) processes the audio
   - WakeNet model detects the wake phrase
   - When detected, `AUDIO_REC_WAKEUP_START` event is triggered

3. **Event Handling**:
   - The `rec_engine_cb` callback handles wake word detection events
   - You can add custom logic here (play sound, turn on LED, etc.)

## Customization

### Adding Response to Wake Word

In `main.c`, modify the `rec_engine_cb` function to add your response:

```c
if (AUDIO_REC_WAKEUP_START == event->type) {
    // Add your code here
    // For example: play a sound, turn on LED, start recording, etc.
    ESP_LOGI(TAG, "Wake word detected - Hi ESP!");
}
```

### Adjusting Sensitivity

You can adjust wake word detection sensitivity in `menuconfig`:
- Navigate to **ESP Speech Recognition** → **Wake Word Settings**
- Adjust threshold values if available

## Troubleshooting

### FreeRTOS Type Errors (`xTimerHandle`, `xSemaphoreHandle`)

If you see errors like:
```
error: unknown type name 'xTimerHandle'
error: unknown type name 'xSemaphoreHandle'
```

**Solution:**
1. Make sure you've run `idf.py reconfigure` after setting the target
2. Verify the config is set:
   ```bash
   grep FREERTOS_ENABLE_BACKWARD_COMPATIBILITY sdkconfig
   ```
3. If it's not set, try:
   ```bash
   idf.py fullclean
   idf.py reconfigure
   idf.py build
   ```

### Model Not Found

If you see errors about model files not found:
1. Check that the model partition size is sufficient (default: 5120K)
2. Verify the model files are in the correct location
3. Rebuild and reflash the model partition

### No Wake Word Detection

1. Check microphone connections
2. Verify audio pipeline is running (check logs)
3. Make sure you're saying "Hi ESP" clearly
4. Adjust microphone gain if needed
5. Check that the model partition was flashed correctly

### Memory Issues

If you encounter memory errors:
1. Increase PSRAM allocation
2. Reduce model size
3. Disable unnecessary features

## References

- [ESP-ADF Documentation](https://docs.espressif.com/projects/esp-adf/en/latest/)
- [ESP-SR Documentation](https://github.com/espressif/esp-sr)
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/)

## License

This project is provided as-is for demonstration purposes.

