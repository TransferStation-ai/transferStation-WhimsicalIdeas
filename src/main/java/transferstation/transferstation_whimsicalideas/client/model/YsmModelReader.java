package transferstation.transferstation_whimsicalideas.client.model;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.mojang.logging.LogUtils;
import net.minecraftforge.fml.ModList;
import net.minecraftforge.fml.loading.FMLPaths;
import org.slf4j.Logger;

import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.nio.file.DirectoryStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.*;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.jar.JarFile;
import java.util.zip.ZipEntry;

public class YsmModelReader {

    private static final Logger LOGGER = LogUtils.getLogger();
    // Each entry: [0] = display name (from ysm.json header.name), [1] = internal path
    private static final CopyOnWriteArrayList<String[]> ysmModelEntries = new CopyOnWriteArrayList<>();
    private static final Random RANDOM = new Random();
    private static volatile boolean initialized = false;

    public static boolean isYsmLoaded() {
        return ModList.get().isLoaded("yes_steve_model");
    }

    public static void initialize() {
        if (initialized) return;
        initialized = true;

        if (!isYsmLoaded()) {
            LOGGER.info("[YsmModelReader] YSM not loaded, skipping");
            return;
        }

        scanBuiltInModels();
        scanUserModels();

        LOGGER.info("[YsmModelReader] Found {} YSM models", ysmModelEntries.size());
    }

    public static void rescan() {
        initialized = false;
        ysmModelEntries.clear();
        initialize();
    }

    public static List<String> getYsmModelNames() {
        List<String> names = new ArrayList<>();
        for (String[] entry : ysmModelEntries) {
            names.add(entry[0]);
        }
        return Collections.unmodifiableList(names);
    }

    public static String getRandomYsmModel() {
        if (ysmModelEntries.isEmpty()) return null;
        String[] entry = ysmModelEntries.get(RANDOM.nextInt(ysmModelEntries.size()));
        return entry[0];
    }

    public static String getRandomYsmModelPath() {
        if (ysmModelEntries.isEmpty()) return null;
        String[] entry = ysmModelEntries.get(RANDOM.nextInt(ysmModelEntries.size()));
        return entry[1];
    }

    public static boolean hasYsmModels() {
        return !ysmModelEntries.isEmpty();
    }

    private static void scanBuiltInModels() {
        try {
            var container = ModList.get().getModContainerById("yes_steve_model");
            if (container.isEmpty()) return;

            var modContainer = container.get();
            java.net.URL location = modContainer.getClass().getProtectionDomain() != null
                ? modContainer.getClass().getProtectionDomain().getCodeSource().getLocation()
                : null;

            if (location != null) {
                var jarPath = java.nio.file.Paths.get(location.toURI());
                if (jarPath.toString().endsWith(".jar")) {
                    try (JarFile jar = new JarFile(jarPath.toFile())) {
                        scanJarBuiltinModels(jar);
                    }
                }
            }

            // Fallback: scan mods/ and libs/ for YSM jars (dev environment / Gradle deobf)
            if (ysmModelEntries.isEmpty()) {
                Path gameDir = FMLPaths.GAMEDIR.get();
                scanModsDirForYsm(gameDir.resolve("mods"));
                scanModsDirForYsm(gameDir.resolve("libs"));
                // Also scan project libs/ (Gradle project root)
                Path projectLibs = Path.of(System.getProperty("user.dir"), "libs");
                if (!projectLibs.equals(gameDir.resolve("libs"))) {
                    scanModsDirForYsm(projectLibs);
                }
            }
        } catch (Exception e) {
            LOGGER.warn("[YsmModelReader] Failed to scan YSM built-in models", e);
        }
    }

    private static void scanModsDirForYsm(Path modsDir) {
        if (!Files.exists(modsDir)) return;
        try (DirectoryStream<Path> stream = Files.newDirectoryStream(modsDir, "*.jar")) {
            for (Path jar : stream) {
                String fileName = jar.getFileName().toString().toLowerCase();
                if (fileName.contains("ysm") || fileName.contains("yes_steve_model")) {
                    try (JarFile jarFile = new JarFile(jar.toFile())) {
                        scanJarBuiltinModels(jarFile);
                    }
                }
            }
        } catch (IOException e) {
            LOGGER.debug("[YsmModelReader] Failed to scan mods directory", e);
        }
    }

    private static void scanJarBuiltinModels(JarFile jar) {
        var entries = jar.entries();
        while (entries.hasMoreElements()) {
            ZipEntry entry = entries.nextElement();
            String name = entry.getName();

            if (name.startsWith("assets/yes_steve_model/builtin/") && name.endsWith("/ysm.json")) {
                String relative = name.substring("assets/yes_steve_model/".length());
                String modelName = relative.substring(0, relative.length() - "/ysm.json".length());

                try (InputStream is = jar.getInputStream(entry)) {
                    String displayName = parseYsmJson(is, modelName);
                    if (displayName != null) {
                        String[] entry_data = new String[]{displayName, modelName};
                        if (!ysmModelEntries.stream().anyMatch(e -> e[0].equals(displayName))) {
                            ysmModelEntries.add(entry_data);
                        }
                    }
                } catch (Exception e) {
                    LOGGER.debug("[YsmModelReader] Failed to parse built-in ysm.json: {}", name);
                }
            }
        }
    }

    private static void scanUserModels() {
        Path ysmDir = FMLPaths.GAMEDIR.get().resolve("yes_steve_model");
        if (!Files.exists(ysmDir)) return;

        try (DirectoryStream<Path> stream = Files.newDirectoryStream(ysmDir)) {
            for (Path packDir : stream) {
                if (!Files.isDirectory(packDir)) continue;
                scanModelPack(packDir);
            }
        } catch (IOException e) {
            LOGGER.warn("[YsmModelReader] Failed to scan user YSM models", e);
        }
    }

    private static void scanModelPack(Path packDir) {
        try (DirectoryStream<Path> stream = Files.newDirectoryStream(packDir)) {
            for (Path modelDir : stream) {
                if (!Files.isDirectory(modelDir)) continue;

                Path ysmJson = modelDir.resolve("ysm.json");
                if (Files.exists(ysmJson)) {
                    String modelName = packDir.getFileName() + "/" + modelDir.getFileName();
                    try (InputStream is = Files.newInputStream(ysmJson)) {
                        String displayName = parseYsmJson(is, modelName);
                        if (displayName != null) {
                            String[] entry = new String[]{displayName, modelName};
                            if (!ysmModelEntries.stream().anyMatch(e -> e[0].equals(displayName))) {
                                ysmModelEntries.add(entry);
                            }
                        }
                    } catch (Exception e) {
                        LOGGER.debug("[YsmModelReader] Failed to parse user ysm.json: {}", ysmJson);
                    }
                }
            }
        } catch (IOException e) {
            LOGGER.debug("[YsmModelReader] Failed to scan model pack: {}", packDir);
        }
    }

    private static String parseYsmJson(InputStream is, String fallbackName) {
        try (InputStreamReader reader = new InputStreamReader(is, StandardCharsets.UTF_8)) {
            JsonObject json = JsonParser.parseReader(reader).getAsJsonObject();

            if (json.has("header")) {
                JsonObject header = json.getAsJsonObject("header");
                if (header.has("name")) {
                    return header.get("name").getAsString();
                }
            }

            if (json.has("name")) {
                return json.get("name").getAsString();
            }
        } catch (Exception e) {
            LOGGER.debug("[YsmModelReader] Failed to parse ysm.json", e);
        }
        return fallbackName;
    }
}
