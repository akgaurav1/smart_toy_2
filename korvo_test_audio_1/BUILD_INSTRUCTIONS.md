# Build Instructions

## Important: FreeRTOS Backward Compatibility

This project requires FreeRTOS backward compatibility to be enabled for ESP-ADF compatibility with ESP-IDF v5.x.

### Step 1: Reconfigure the Project

After setting up the environment, you **must** reconfigure the project to apply the settings from `sdkconfig.defaults`:

```bash
# Set up environment
export IDF_PATH=~/esp/esp-idf
export ADF_PATH=~/esp/esp-adf
. $IDF_PATH/export.sh

# Navigate to project directory
cd /home/gaurav/esp/smart_toy_1/korvo_test_audio_1

# Set target
idf.py set-target esp32s3

# Reconfigure to apply sdkconfig.defaults
idf.py reconfigure
```

### Step 2: Verify Configuration

Check that `CONFIG_FREERTOS_ENABLE_BACKWARD_COMPATIBILITY` is set:

```bash
grep FREERTOS_ENABLE_BACKWARD_COMPATIBILITY sdkconfig
```

You should see:
```
CONFIG_FREERTOS_ENABLE_BACKWARD_COMPATIBILITY=y
```

If you see `# CONFIG_FREERTOS_ENABLE_BACKWARD_COMPATIBILITY is not set`, the configuration wasn't applied. Try:

```bash
idf.py fullclean
idf.py reconfigure
```

### Step 3: Build

```bash
idf.py build
```

### Step 4: Flash and Monitor

```bash
idf.py -p PORT flash monitor
```

## Troubleshooting

### Error: `unknown type name 'xTimerHandle'`

This means the backward compatibility config wasn't applied. Follow Step 1 and Step 2 above.

### Error: `unknown type name 'xSemaphoreHandle'`

Same issue - reconfigure the project as described above.

### Config Not Applying

If `sdkconfig.defaults` settings aren't being applied:

1. Delete `sdkconfig` and `sdkconfig.old`:
   ```bash
   rm sdkconfig sdkconfig.old
   ```

2. Reconfigure:
   ```bash
   idf.py reconfigure
   ```

3. Verify the config is set:
   ```bash
   grep FREERTOS_ENABLE_BACKWARD_COMPATIBILITY sdkconfig
   ```

