package transferstation.transferstation_whimsicalideas.client;

import com.mojang.logging.LogUtils;
import org.slf4j.Logger;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

/**
 * Locates the Steam installation (and Garry's Mod content) from OS environment
 * variables and well-known default install paths, without requiring the user to
 * type a path manually.
 *
 * <p>Steam stores its library on the drive where it is installed, and also in
 * {@code <Steam>\steamapps\libraryfolders.vdf} for additional libraries. For the
 * common default install, the path is derived from the program-files environment
 * variables (which on Windows also reflect a differently-lettered drive, e.g.
 * {@code D:\Program Files (x86)\Steam}).
 */
public final class SteamLocator {
    private static final Logger LOGGER = LogUtils.getLogger();

    private SteamLocator() {
    }

    /** Candidates for the Steam root, in priority order (most specific first). */
    private static List<Path> steamCandidatesFromEnv() {
        Set<Path> seen = new LinkedHashSet<>();
        addExplicit(seen, System.getenv("SteamPath"));
        addExplicit(seen, System.getenv("STEAM_PATH"));
        addExplicit(seen, System.getenv("SteamInstallPath"));

        // Program files (x86) is the default Steam install location.
        addProgramFiles(seen, "ProgramFiles(x86)");
        addProgramFiles(seen, "ProgramW6432");
        addProgramFiles(seen, "ProgramFiles");

        // Common hard-coded defaults as a last resort.
        addExplicit(seen, Paths.get("C:\\Program Files (x86)\\Steam"));
        addExplicit(seen, Paths.get("C:\\Program Files\\Steam"));
        addExplicit(seen, Paths.get("D:\\Steam"));
        addExplicit(seen, Paths.get("D:\\Program Files (x86)\\Steam"));
        addExplicit(seen, Paths.get("E:\\Steam"));
        return new ArrayList<>(seen);
    }

    private static void addExplicit(Set<Path> seen, Path p) {
        if (p != null) {
            seen.add(p.toAbsolutePath().normalize());
        }
    }

    private static void addExplicit(Set<Path> seen, String s) {
        if (s != null && !s.isBlank()) {
            addExplicit(seen, Paths.get(s));
        }
    }

    private static void addProgramFiles(Set<Path> seen, String envName) {
        String pf = System.getenv(envName);
        if (pf == null || pf.isBlank()) return;
        addExplicit(seen, Paths.get(pf).resolve("Steam"));
    }

    /** Returns the location of the Steam executable's directory (Steam root), or null. */
    public static Path findSteamRoot() {
        for (Path cand : steamCandidatesFromEnv()) {
            if (Files.isDirectory(cand.resolve("steamapps"))) {
                return cand;
            }
        }
        return null;
    }

    /**
     * Returns the Garry's Mod content root
     * ({@code <Steam>\steamapps\common\GarrysMod}), or null if not found.
     */
    public static Path findGarrysMod() {
        Path steam = findSteamRoot();
        if (steam == null) return null;
        Path gmod = steam.resolve("steamapps").resolve("common").resolve("GarrysMod");
        return Files.isDirectory(gmod) ? gmod : null;
    }

    /**
     * Returns the {@code garrysmod} content directory
     * ({@code <GarrysMod>\garrysmod}), or null if not found.
     */
    public static Path findGarrysModContent() {
        Path gmod = findGarrysMod();
        if (gmod == null) return null;
        Path content = gmod.resolve("garrysmod");
        return Files.isDirectory(content) ? content : null;
    }

    /**
     * Discovers unpacked addon directories directly under
     * {@code <GarrysMod>\garrysmod\addons}. Each returned path is the root of an
     * addon (the directory holding {@code models/} and/or an {@code addon.json}).
     */
    public static List<Path> findGmodAddons() {
        List<Path> result = new ArrayList<>();
        Path content = findGarrysModContent();
        if (content == null) return result;
        Path addons = content.resolve("addons");
        if (!Files.isDirectory(addons)) return result;
        try (var stream = Files.newDirectoryStream(addons)) {
            for (Path addon : stream) {
                if (!Files.isDirectory(addon)) continue;
                // Only unpacked, content-bearing addons (a .gma is a single file).
                if (Files.isDirectory(addon.resolve("models"))
                        || Files.isDirectory(addon.resolve("materials"))
                        || Files.isRegularFile(addon.resolve("addon.json"))) {
                    result.add(addon);
                }
            }
        } catch (IOException e) {
            LOGGER.debug("[SteamLocator] Failed to list addons: {}", e.getMessage());
        }
        return result;
    }

    /** Whether the current OS looks like Windows. */
    public static boolean isWindows() {
        return System.getProperty("os.name", "").toLowerCase(Locale.ROOT).contains("win");
    }
}
