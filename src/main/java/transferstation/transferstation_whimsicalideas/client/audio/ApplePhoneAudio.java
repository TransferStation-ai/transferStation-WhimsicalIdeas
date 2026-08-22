package transferstation.transferstation_whimsicalideas.client.audio;

import com.mojang.blaze3d.audio.OggAudioStream;
import com.mojang.logging.LogUtils;
import net.minecraft.Util;
import net.minecraft.client.Minecraft;
import net.minecraft.resources.ResourceLocation;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.ItemStack;
import org.lwjgl.BufferUtils;
import org.lwjgl.openal.AL;
import org.lwjgl.openal.AL10;
import org.lwjgl.openal.ALC;
import org.lwjgl.openal.ALC10;
import org.lwjgl.openal.ALCCapabilities;
import org.slf4j.Logger;
import transferstation.transferstation_whimsicalideas.item.ApplePhoneItem;

import javax.sound.sampled.AudioFormat;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.IntBuffer;
import java.util.concurrent.CompletableFuture;

/**
 * 苹果手机手持音频控制器。
 * <p>
 * Minecraft 的 OpenAL context 由 SoundEngine 在独立线程（SoundEngineExecutor）创建，
 * 且 vanilla 播放接口不支持对单个声音实例做暂停/续播。因此本类自建一个独立 OpenAL
 * context（在客户端线程创建，之后所有 AL 调用均在同一线程），直接管理一个 source：
 * <ul>
 *   <li>手持（主手或副手）：未播放则开始播放；暂停中则续播（不重播）；已自然播完则从头重播。</li>
 *   <li>离手：正在播放则暂停（保留播放位置）。</li>
 * </ul>
 */
public final class ApplePhoneAudio {

    private static final Logger LOGGER = LogUtils.getLogger();
    private static final ResourceLocation SOUND_LOCATION =
            ResourceLocation.fromNamespaceAndPath("transferstation_whimsicalideas", "sounds/apple_phone.ogg");

    private static boolean openAlReady;
    private static boolean initAttempted;
    private static long deviceHandle;
    private static long contextHandle;
    private static int bufferId = -1;
    private static int sourceId = -1;
    private static boolean ready = false;
    private static CompletableFuture<PcmData> pendingLoad;

    private ApplePhoneAudio() {
    }

    /** 每 tick 调用（客户端线程）。 */
    public static void tick() {
        Minecraft mc = Minecraft.getInstance();
        if (mc.player == null || mc.level == null) {
            cleanupIfNeeded();
            return;
        }
        if (!ensureOpenAl()) {
            return;
        }

        boolean held = isHoldingPhone(mc.player);
        if (held) {
            ensureReady();
            if (ready) {
                int state = AL10.alGetSourcei(sourceId, AL10.AL_SOURCE_STATE);
                if (state == AL10.AL_PAUSED || state == AL10.AL_INITIAL || state == AL10.AL_STOPPED) {
                    AL10.alSourcePlay(sourceId);
                }
            }
        } else {
            if (ready) {
                int state = AL10.alGetSourcei(sourceId, AL10.AL_SOURCE_STATE);
                if (state == AL10.AL_PLAYING) {
                    AL10.alSourcePause(sourceId);
                }
            }
        }
    }

    /**
     * 创建独立的 OpenAL device + context 并绑定到当前（客户端）线程。
     * <p>
     * Minecraft 的 SoundEngine 在自己的线程（SoundEngineExecutor）上创建 context。
     * 但 LWJGL 的 {@code ALC.create()} 只加载 native 库，不创建 device/context，
     * 且在 OpenAL 已被 SoundEngine 初始化后再次调用会抛 IllegalStateException。
     * 因此这里直接使用 {@code alcOpenDevice / alcCreateContext / alcMakeContextCurrent}
     * 创建属于本客户端线程的独立 device + context。
     */
    private static boolean ensureOpenAl() {
        if (openAlReady) {
            return true;
        }
        if (initAttempted) {
            return false;
        }
        initAttempted = true;
        try {
            deviceHandle = ALC10.alcOpenDevice((CharSequence) null);
            if (deviceHandle == 0L) {
                throw new IllegalStateException("Failed to open OpenAL device");
            }
            ALCCapabilities alcCapabilities = ALC.createCapabilities(deviceHandle);
            contextHandle = ALC10.alcCreateContext(deviceHandle, (IntBuffer) null);
            if (contextHandle == 0L) {
                throw new IllegalStateException("Failed to create OpenAL context");
            }
            if (!ALC10.alcMakeContextCurrent(contextHandle)) {
                throw new IllegalStateException("Failed to make OpenAL context current");
            }
            AL.createCapabilities(alcCapabilities);
            openAlReady = true;
            LOGGER.info("[ApplePhone] Independent OpenAL context created");
            return true;
        } catch (Throwable t) {
            LOGGER.error("[ApplePhone] Failed to create OpenAL context", t);
            cleanup();
            return false;
        }
    }

    /**
     * 是否处于"播放手机"的检视状态：主手/副手持着，或正在使用（右键举起检视）。
     */
    private static boolean isHoldingPhone(Player player) {
        if (player.isUsingItem()) {
            ItemStack useItem = player.getUseItem();
            if (useItem.getItem() instanceof ApplePhoneItem) {
                return true;
            }
        }
        ItemStack main = player.getMainHandItem();
        ItemStack off = player.getOffhandItem();
        return main.getItem() instanceof ApplePhoneItem || off.getItem() instanceof ApplePhoneItem;
    }

    private static void ensureReady() {
        if (ready) {
            return;
        }
        if (pendingLoad == null) {
            pendingLoad = CompletableFuture.supplyAsync(ApplePhoneAudio::decode, Util.backgroundExecutor());
        }
        if (pendingLoad.isDone()) {
            try {
                PcmData data = pendingLoad.getNow(null);
                pendingLoad = null;
                if (data != null) {
                    createResources(data);
                }
            } catch (Exception e) {
                pendingLoad = null;
                LOGGER.error("[ApplePhone] Failed to create OpenAL resources", e);
            }
        }
    }

    private static PcmData decode() {
        try {
            var opt = Minecraft.getInstance().getResourceManager().getResource(SOUND_LOCATION);
            if (opt.isEmpty()) {
                LOGGER.warn("[ApplePhone] Sound resource not found: {}", SOUND_LOCATION);
                return null;
            }
            try (InputStream in = opt.get().open()) {
                OggAudioStream stream = new OggAudioStream(in);
                AudioFormat format = stream.getFormat();
                ByteBuffer pcm = stream.readAll();
                int alFormat = toOpenAlFormat(format);
                int sampleRate = (int) format.getSampleRate();
                return new PcmData(pcm, alFormat, sampleRate);
            }
        } catch (Exception e) {
            LOGGER.error("[ApplePhone] Failed to decode sound", e);
            return null;
        }
    }

    /** 等价于 OpenAlUtil.audioFormatToOpenAl（该类方法非 public，自行实现）。 */
    private static int toOpenAlFormat(AudioFormat format) {
        int channels = format.getChannels();
        int bits = format.getSampleSizeInBits();
        if (channels == 1) {
            return bits == 8 ? AL10.AL_FORMAT_MONO8 : AL10.AL_FORMAT_MONO16;
        }
        if (channels == 2) {
            return bits == 8 ? AL10.AL_FORMAT_STEREO8 : AL10.AL_FORMAT_STEREO16;
        }
        throw new IllegalArgumentException("Unsupported audio channel count: " + channels);
    }

    private static void createResources(PcmData data) {
        try {
            IntBuffer buf = BufferUtils.createIntBuffer(1);
            AL10.alGenBuffers(buf);
            bufferId = buf.get(0);
            AL10.alBufferData(bufferId, data.format(), data.pcm(), data.sampleRate());

            IntBuffer src = BufferUtils.createIntBuffer(1);
            AL10.alGenSources(src);
            sourceId = src.get(0);
            AL10.alSourcei(sourceId, AL10.AL_BUFFER, bufferId);
            AL10.alSourcei(sourceId, AL10.AL_SOURCE_RELATIVE, AL10.AL_TRUE);
            AL10.alSource3f(sourceId, AL10.AL_POSITION, 0f, 0f, 0f);
            AL10.alSourcef(sourceId, AL10.AL_GAIN, 1.0f);

            ready = true;
            LOGGER.info("[ApplePhone] OpenAL source ready");
        } catch (Exception e) {
            LOGGER.error("[ApplePhone] Failed to create OpenAL buffer/source", e);
            cleanup();
        }
    }

    /** 离开世界时释放资源，并允许下次进入世界重新初始化 OpenAL。 */
    private static void cleanupIfNeeded() {
        if (openAlReady || deviceHandle != 0L || contextHandle != 0L
                || ready || bufferId != -1 || sourceId != -1 || pendingLoad != null) {
            if (pendingLoad != null) {
                pendingLoad = null;
            }
            cleanup();
        }
        initAttempted = false;
    }

    private static void cleanup() {
        try {
            if (openAlReady) {
                if (sourceId != -1) {
                    AL10.alDeleteSources(sourceId);
                }
                if (bufferId != -1) {
                    AL10.alDeleteBuffers(bufferId);
                }
            }
        } catch (Throwable e) {
            LOGGER.debug("[ApplePhone] OpenAL cleanup error (ignored)", e);
        }
        sourceId = -1;
        bufferId = -1;
        ready = false;
        try {
            if (contextHandle != 0L) {
                ALC10.alcMakeContextCurrent(0L);
                ALC10.alcDestroyContext(contextHandle);
                contextHandle = 0L;
            }
            if (deviceHandle != 0L) {
                ALC10.alcCloseDevice(deviceHandle);
                deviceHandle = 0L;
            }
        } catch (Throwable e) {
            LOGGER.debug("[ApplePhone] OpenAL context cleanup error (ignored)", e);
        }
        openAlReady = false;
        pendingLoad = null;
    }

    private record PcmData(ByteBuffer pcm, int format, int sampleRate) {
    }
}