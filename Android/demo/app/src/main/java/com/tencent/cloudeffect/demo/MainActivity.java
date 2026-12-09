package com.tencent.cloudeffect.demo;

import android.Manifest;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.os.SystemClock;
import android.util.Log;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.NonNull;
import androidx.appcompat.app.AppCompatActivity;
import androidx.core.app.ActivityCompat;
import androidx.core.content.ContextCompat;

import com.tencent.cloudeffect.TCloudEffectAudioFrame;
import com.tencent.cloudeffect.TCloudEffectEditingType;
import com.tencent.cloudeffect.TCloudEffectError;
import com.tencent.cloudeffect.TCloudEffectExternalInput;
import com.tencent.cloudeffect.TCloudEffectRealtime;
import com.tencent.cloudeffect.TCloudEffectRealtimeClient;
import com.tencent.cloudeffect.TCloudEffectRealtimeOptions;
import com.tencent.cloudeffect.TCloudEffectRealtimeState;
import com.tencent.cloudeffect.TCloudEffectRealtimeStateName;
import com.tencent.cloudeffect.TCloudEffectResultStreamListener;
import com.tencent.cloudeffect.TCloudEffectRtcInfo;
import com.tencent.cloudeffect.TCloudEffectUpdateResult;
import com.tencent.cloudeffect.TCloudEffectVideoFrame;
import com.tencent.cloudeffect.TCloudEffectVideoProfile;

import java.nio.ByteBuffer;

/**
 * 云特效 Android Demo —— 实时链路版。
 *
 * <p>接入方只填凭证与参考图；采集、进房、推流、建任务、订阅、渲染全部由
 * {@link TCloudEffectRealtime} 完成。顺序（先推流、后建流、再订阅）已经收在 SDK 里。
 *
 * <p>⚠️ SecretKey 只在本机用于签名，不会上传。生产环境请放到业务服务器上算。
 */
public class MainActivity extends AppCompatActivity {

    private static final int REQ_PERMISSION = 1001;

    /**
     * 采集参数：竖屏 720×1280@20fps，1800 kbps。
     * ⚠️ width/height 决定编码方向：手机竖屏直播必须传 portrait，否则上游拿到横向画面，
     *    AI 输出也会是横向的（本地预览由系统旋转，看起来仍是竖屏，容易误判）。
     */
    private static final TCloudEffectVideoProfile CAPTURE_PROFILE =
            new TCloudEffectVideoProfile(720, 1280, 20, 1800);

    /** 外部输入演示：较小的画幅，测试图案由 CPU 生成。 */
    private static final TCloudEffectVideoProfile EXTERNAL_PROFILE =
            new TCloudEffectVideoProfile(360, 640, 24, 800);

    private EditText editAppId;
    private EditText editSecret;
    private EditText editImage;
    private TextView btnToggleConfig;
    private LinearLayout configFields;
    private Button btnStart;
    private Button btnSwitch;
    private Button btnStop;
    private CheckBox checkExternal;
    private CheckBox checkResultTap;
    private volatile boolean externalRunning;
    private Thread externalThread;
    private int resultVideoFrames;
    private int resultAudioFrames;
    private TextView statePill;
    private TextView roomLabel;
    private TextView statsOverlay;
    private TextView videoPlaceholder;

    private FrameLayout localStage;
    private FrameLayout remoteStage;

    private TCloudEffectRealtimeClient rt;

    private String roomId;
    private String imageA = "";
    private String imageB = "";
    private String currentImage = "";
    private TCloudEffectEditingType editingType = TCloudEffectEditingType.VIRTUAL_TRYON;
    private int sdkAppId;
    private String secretKey;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        editAppId = findViewById(R.id.edit_appid);
        editSecret = findViewById(R.id.edit_secret);
        editImage = findViewById(R.id.edit_image);
        btnToggleConfig = findViewById(R.id.btn_toggle_config);
        configFields = findViewById(R.id.config_fields);
        btnStart = findViewById(R.id.btn_start);
        btnSwitch = findViewById(R.id.btn_switch);
        btnStop = findViewById(R.id.btn_stop);
        checkExternal = findViewById(R.id.check_external);
        checkResultTap = findViewById(R.id.check_result_tap);
        statePill = findViewById(R.id.state_pill);
        roomLabel = findViewById(R.id.room_label);
        statsOverlay = findViewById(R.id.stats_overlay);
        videoPlaceholder = findViewById(R.id.video_placeholder);
        localStage = findViewById(R.id.local_view);
        remoteStage = findViewById(R.id.remote_view);

        // 测试配置预填：值来自不入库的 demo.properties，构建时注入
        if (!BuildConfig.DEMO_APP_ID.isEmpty()) editAppId.setText(BuildConfig.DEMO_APP_ID);
        if (!BuildConfig.DEMO_SECRET_KEY.isEmpty()) editSecret.setText(BuildConfig.DEMO_SECRET_KEY);
        if (!BuildConfig.DEMO_IMAGE_URL.isEmpty()) editImage.setText(BuildConfig.DEMO_IMAGE_URL);

        boolean showConfig = BuildConfig.DEMO_APP_ID.isEmpty();
        configFields.setVisibility(showConfig ? View.VISIBLE : View.GONE);
        btnToggleConfig.setText(showConfig ? R.string.btn_collapse : R.string.btn_expand);
        btnToggleConfig.setOnClickListener(v -> {
            boolean show = configFields.getVisibility() != View.VISIBLE;
            configFields.setVisibility(show ? View.VISIBLE : View.GONE);
            btnToggleConfig.setText(show ? R.string.btn_collapse : R.string.btn_expand);
        });

        setDoneAction(editAppId);
        setDoneAction(editSecret);
        setDoneAction(editImage);
        btnStart.setOnClickListener(v -> start());
        btnSwitch.setOnClickListener(v -> switchEffect());
        btnStop.setOnClickListener(v -> stopAll());

        setButtonEnabled(btnStart, true);
        setButtonEnabled(btnSwitch, false);
        setButtonEnabled(btnStop, false);
        statsOverlay.setText(R.string.stats_empty);
        videoPlaceholder.setText(R.string.placeholder_effect);
        videoPlaceholder.setVisibility(View.VISIBLE);
        updateOverlay("idle");

        if (!hasPermissions()) {
            ActivityCompat.requestPermissions(this,
                    new String[]{Manifest.permission.CAMERA, Manifest.permission.RECORD_AUDIO},
                    REQ_PERMISSION);
        }
    }

    private boolean hasPermissions() {
        return ContextCompat.checkSelfPermission(this, Manifest.permission.CAMERA)
                == PackageManager.PERMISSION_GRANTED
                && ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO)
                == PackageManager.PERMISSION_GRANTED;
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, @NonNull String[] permissions,
                                           @NonNull int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQ_PERMISSION && !hasPermissions()) {
            toast(getString(R.string.toast_permission_required));
        }
    }

    /* ============================ 开始 ============================ */

    private void start() {
        boolean external = checkExternal != null && checkExternal.isChecked();
        if (!external && !hasPermissions()) {
            ActivityCompat.requestPermissions(this,
                    new String[]{Manifest.permission.CAMERA, Manifest.permission.RECORD_AUDIO},
                    REQ_PERMISSION);
            toast(getString(R.string.toast_permission_missing));
            return;
        }
        String appIdText = editAppId.getText().toString().trim();
        String secret = editSecret.getText().toString().trim();
        String image = editImage.getText().toString().trim();
        if (appIdText.isEmpty() || secret.isEmpty() || image.isEmpty()) {
            toast(getString(R.string.toast_credentials_required));
            return;
        }
        try {
            sdkAppId = Integer.parseInt(appIdText);
        } catch (NumberFormatException e) {
            toast(getString(R.string.toast_credentials_required));
            return;
        }
        secretKey = secret;
        imageA = image;
        imageB = BuildConfig.DEMO_IMAGE_URL2.isEmpty() ? imageA : BuildConfig.DEMO_IMAGE_URL2;
        currentImage = imageA;

        roomId = "demo_" + (System.currentTimeMillis() % 100000);
        String anchorId = "push_" + roomId;
        String effectUserId = "ai_" + roomId;
        editingType = TCloudEffectEditingType.VIRTUAL_TRYON;

        setButtonEnabled(btnStart, false);
        setButtonEnabled(btnSwitch, false);
        setButtonEnabled(btnStop, true);
        statsOverlay.setText(R.string.stats_empty);
        videoPlaceholder.setText(R.string.placeholder_connecting);
        videoPlaceholder.setVisibility(View.VISIBLE);
        updateOverlay("publishing");

        final String anchorSig = GenerateTestUserSig.genTestUserSig(sdkAppId, anchorId, secretKey);
        final String effectSig = GenerateTestUserSig.genTestUserSig(sdkAppId, effectUserId, secretKey);
        TCloudEffectRtcInfo rtcInfo = new TCloudEffectRtcInfo()
                .setAppId(String.valueOf(sdkAppId))
                .setRoomId(roomId)
                .setAnchorId(anchorId)
                .setEffectUserId(effectUserId)
                // ⚠️ demo：本地现签。生产环境应由业务服务器签发短有效期签名并缓存。
                .setUserSigProvider(userId -> anchorId.equals(userId) ? anchorSig : effectSig);

        TCloudEffectRealtimeOptions options = new TCloudEffectRealtimeOptions()
                .setRtcInfo(rtcInfo)
                .setImageUrl(currentImage)
                .setEditingType(editingType)
                .setVideoContainer(remoteStage)
                .setCameraContainer(localStage);

        rt = TCloudEffectRealtime.createRealtimeClient(options);
        if (rt == null) {
            log("Create failed: invalid parameters");
            toast(getString(R.string.toast_create_failed));
            resetSessionUI();
            updateOverlay("idle");
            return;
        }

        rt.setOnStateChangeListener(state -> {
            log("State " + TCloudEffectRealtimeStateName.of(state));
            updateOverlay(TCloudEffectRealtimeStateName.of(state));
            if (state == TCloudEffectRealtimeState.LIVE) {
                videoPlaceholder.setVisibility(View.GONE);
                setButtonEnabled(btnSwitch, true);
                setButtonEnabled(btnStop, true);
                setButtonEnabled(btnStart, false);
            } else if (state == TCloudEffectRealtimeState.FAILED
                    || state == TCloudEffectRealtimeState.ENDED) {
                resetSessionUI();
                if (state == TCloudEffectRealtimeState.ENDED) updateOverlay("ended");
            }
        });
        rt.setOnErrorListener((message, error) -> runOnUiThread(() -> {
            log("onError: " + message + " code=" + error.getCode());
            toast(message);
            // 采集阶段失败留在 IDLE，可重试
            if (rt != null && rt.getState() == TCloudEffectRealtimeState.IDLE) {
                resetSessionUI();
            }
        }));
        rt.setLogger(message -> log("[sdk] " + message));

        if (checkResultTap.isChecked()) {
            resultVideoFrames = 0;
            resultAudioFrames = 0;
            rt.setResultStreamListener(new TCloudEffectResultStreamListener() {
                @Override
                public void onVideoFrame(TCloudEffectVideoFrame frame) {
                    resultVideoFrames++;
                    if (resultVideoFrames % 30 == 1) {
                        log("Result video frame #" + resultVideoFrames + " "
                                + frame.width + "x" + frame.height
                                + " ts=" + frame.timestampMs);
                    }
                }

                @Override
                public void onAudioFrame(TCloudEffectAudioFrame frame) {
                    resultAudioFrames++;
                    if (resultAudioFrames % 50 == 1) {
                        log("Result audio frame #" + resultAudioFrames + " "
                                + frame.sampleRate + "Hz " + frame.channels + "ch");
                    }
                }
            });
            log("Result stream tap enabled; videoContainer stays blank by design");
        }

        log("Capture + start: room=" + roomId + " anchor=" + anchorId
                + " external=" + external);
        if (external) {
            TCloudEffectExternalInput input = rt.createExternalInput(EXTERNAL_PROFILE);
            startExternalFrames(input);
            rt.start();
        } else {
            rt.createCameraInput(CAPTURE_PROFILE).start();
        }
    }

    /** Demo 用：按 24fps 生成 NV21 测试图案，不打开摄像头。 */
    private void startExternalFrames(TCloudEffectExternalInput input) {
        stopExternalFrames();
        externalRunning = true;
        final int width = 360;
        final int height = 640;
        final int size = width * height * 3 / 2;
        externalThread = new Thread(() -> {
            long frame = 0;
            while (externalRunning) {
                ByteBuffer buffer = ByteBuffer.allocateDirect(size);
                for (int y = 0; y < height; y++) {
                    for (int x = 0; x < width; x++) {
                        int bar = (x * 8) / width;
                        int value = 40 + bar * 24 + (int) ((frame / 6) % 16);
                        buffer.put((byte) value);
                    }
                }
                for (int i = 0; i < width * height / 2; i++) {
                    buffer.put((byte) 128);
                }
                buffer.flip();
                input.pushVideoFrame(new TCloudEffectVideoFrame(
                        buffer, width, height,
                        TCloudEffectVideoFrame.PixelFormat.NV21,
                        SystemClock.elapsedRealtime()));
                frame++;
                try {
                    Thread.sleep(1000 / 24);
                } catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                    return;
                }
            }
        }, "external-test-frames");
        externalThread.start();
    }

    private void stopExternalFrames() {
        externalRunning = false;
        Thread thread = externalThread;
        externalThread = null;
        if (thread != null) thread.interrupt();
    }

    /* ============================ 切换 / 结束 ============================ */

    private void switchEffect() {
        if (rt == null) {
            toast(getString(R.string.toast_task_not_live));
            return;
        }
        currentImage = imageA.equals(currentImage) ? imageB : imageA;
        editingType = editingType == TCloudEffectEditingType.VIRTUAL_TRYON
                ? TCloudEffectEditingType.STYLE_TRANSFER
                : TCloudEffectEditingType.VIRTUAL_TRYON;
        TCloudEffectUpdateResult result = rt.updateEffect(currentImage, editingType);
        log("Switch → " + editingType.getValue() + " " + currentImage + " result=" + result);
        if (result == TCloudEffectUpdateResult.NOT_READY) {
            toast(getString(R.string.toast_task_not_live));
        } else if (result == TCloudEffectUpdateResult.ACCEPTED) {
            toast(getString(R.string.toast_switched, editingType.getValue()));
        }
    }

    private void stopAll() {
        stopExternalFrames();
        if (rt != null) {
            rt.stop();
            log("Stop requested");
        }
        resetSessionUI();
        updateOverlay("ended");
    }

    private void resetSessionUI() {
        stopExternalFrames();
        setButtonEnabled(btnStart, true);
        setButtonEnabled(btnSwitch, false);
        setButtonEnabled(btnStop, false);
        videoPlaceholder.setText(R.string.placeholder_effect);
        videoPlaceholder.setVisibility(View.VISIBLE);
        statsOverlay.setText(R.string.stats_empty);
    }

    /* ============================ 工具 ============================ */

    private void setButtonEnabled(Button button, boolean enabled) {
        button.setEnabled(enabled);
        button.setAlpha(enabled ? 1.0f : 0.42f);
    }

    private void updateOverlay(String state) {
        statePill.setText(state);
        roomLabel.setText(getString(R.string.room_format, roomId == null ? "-" : roomId));

        int pillBackground = R.drawable.bg_pill_state;
        int pillText = 0xFF3DDC97;
        if ("live".equals(state)) {
            pillBackground = R.drawable.bg_pill_active;
            pillText = 0xFF0B0F0C;
        } else if ("failed".equals(state) || "ended".equals(state)) {
            pillBackground = R.drawable.bg_pill_ended;
            pillText = 0xFFFF7A85;
        }
        statePill.setBackgroundResource(pillBackground);
        statePill.setTextColor(pillText);
    }

    /** 诊断日志只进 Logcat，不再显示在界面上。 */
    private void log(String line) {
        Log.i("EffectDemo", line);
    }

    private void toast(String msg) {
        runOnUiThread(() -> Toast.makeText(this, msg, Toast.LENGTH_SHORT).show());
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        stopAll();
        rt = null;
    }

    private void setDoneAction(EditText field) {
        if (field == null) return;
        field.setImeOptions(EditorInfo.IME_ACTION_DONE);
        field.setOnEditorActionListener((v, actionId, event) -> {
            if (actionId == EditorInfo.IME_ACTION_DONE) {
                v.clearFocus();
                InputMethodManager imm = (InputMethodManager) getSystemService(INPUT_METHOD_SERVICE);
                if (imm != null) imm.hideSoftInputFromWindow(v.getWindowToken(), 0);
                return true;
            }
            return false;
        });
    }
}
