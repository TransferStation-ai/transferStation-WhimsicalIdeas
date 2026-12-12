package transferstation.transferstation_whimsicalideas.client.model;

import com.mojang.logging.LogUtils;
import org.slf4j.Logger;

import java.lang.management.ManagementFactory;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Phase-A instrumentation (对标 Source TextureBudgetPanel / showbudget_texture).
 *
 * 打印一行 INFO（每 5s，格式固定便于 grep "[MemProbe]"），定位 "Image is not allocated"
 * OOM 的占比：Java 堆、进程已提交内存、物理剩余、Java 侧 cachedNativeImage 累计字节、
 * entries/registry 数量、native 解码贴图缓存字节、buildMeshes 调用计数。
 *
 * 验证一轮后可把级别降为 DEBUG（见计划 风险节）。
 */
final class MemoryProbe {
    private static final Logger LOGGER = LogUtils.getLogger();
    private static final AtomicBoolean STARTED = new AtomicBoolean(false);

    private MemoryProbe() {}

    /** 幂等启动；模型加载路径（registerTexture / buildMeshes / nativeLoadModel）调用。 */
    static void ensureStarted() {
        if (!STARTED.compareAndSet(false, true)) return;
        Thread t = new Thread(MemoryProbe::loop, "MemoryProbe");
        t.setDaemon(true);
        t.start();
        LOGGER.info("[MemProbe] started (5s interval)");
    }

    private static void loop() {
        while (true) {
            try {
                Thread.sleep(5000L);
                logOnce();
            } catch (InterruptedException ie) {
                return;
            } catch (Throwable t) {
                LOGGER.warn("[MemProbe] sample failed: {}", t.toString());
            }
        }
    }

    private static void logOnce() {
        Runtime rt = Runtime.getRuntime();
        long heapUsed = rt.totalMemory() - rt.freeMemory();
        long heapMax = rt.maxMemory();

        long procCommitted = -1, physFree = -1, physTotal = -1;
        try {
            if (ManagementFactory.getOperatingSystemMXBean()
                    instanceof com.sun.management.OperatingSystemMXBean os) {
                procCommitted = os.getCommittedVirtualMemorySize();
                physFree = os.getFreePhysicalMemorySize();
                physTotal = os.getTotalPhysicalMemorySize();
            }
        } catch (Throwable ignored) {
        }

        long cachedImgBytes = -1;
        int entries = -1, registered = -1;
        try {
            TextureColorResolver r = ModelLoadManager.getColorResolver();
            registered = r.registeredTextureCount();
            long bytes = 0;
            int count = 0;
            for (TextureColorResolver.TextureEntry e : r.getAllEntries().values()) {
                count++;
                com.mojang.blaze3d.platform.NativeImage img = e.getCachedNativeImage();
                if (img != null) {
                    bytes += (long) img.getWidth() * (long) img.getHeight() * 4L;
                }
            }
            cachedImgBytes = bytes;
            entries = count;
        } catch (Throwable ignored) {
        }

        long nativeTexBytes = -1;
        try {
            nativeTexBytes = GmodNativeBridge.nativeGetTextureCacheBytes();
        } catch (Throwable ignored) {
        }

        int buildMeshes = ModelLoadManager.BUILD_MESHES_COUNT.get();

        LOGGER.info(
            "[MemProbe] heapUsed={} heapMax={} procCommitted={} physFree={} physTotal={} cachedImg={} entries={} registered={} nativeTexCache={} buildMeshes={}",
            mb(heapUsed), mb(heapMax), mb(procCommitted), mb(physFree), mb(physTotal),
            mb(cachedImgBytes), entries, registered, mb(nativeTexBytes), buildMeshes);
    }

    private static String mb(long bytes) {
        if (bytes < 0) return "-";
        return String.format("%.1fMB", bytes / 1048576.0);
    }
}
