package transferstation.transferstation_whimsicalideas.client.camera;

import com.mojang.logging.LogUtils;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.phys.Vec3;
import net.minecraftforge.client.event.ViewportEvent;
import net.minecraftforge.eventbus.api.SubscribeEvent;
import net.minecraftforge.fml.common.Mod;
import org.joml.Quaternionf;
import org.slf4j.Logger;
import transferstation.transferstation_whimsicalideas.Transferstation_whimsicalideas;
import transferstation.transferstation_whimsicalideas.client.model.PhysicsBridge;

import java.util.Map;
import java.util.UUID;
import java.util.concurrent.ConcurrentHashMap;

@Mod.EventBusSubscriber(modid = Transferstation_whimsicalideas.MODID, bus = Mod.EventBusSubscriber.Bus.FORGE, value = net.minecraftforge.api.distmarker.Dist.CLIENT)
public class PlayerRagdollCameraHandler {

    private static final Logger LOGGER = LogUtils.getLogger();

    private static final Map<UUID, PlayerRagdollData> playerRagdolls = new ConcurrentHashMap<>();

    private static boolean enabled = true;
    private static float cameraSmoothing = 0.15f;
    private static float maxCameraOffset = 0.5f;
    private static boolean applyRoll = true;
    private static boolean applyPitch = true;
    private static boolean applyYaw = true;

    public static void setEnabled(boolean enabled) {
        PlayerRagdollCameraHandler.enabled = enabled;
    }

    public static boolean isEnabled() {
        return enabled;
    }

    public static void setCameraSmoothing(float smoothing) {
        cameraSmoothing = Math.max(0.0f, Math.min(1.0f, smoothing));
    }

    public static void setMaxCameraOffset(float offset) {
        maxCameraOffset = Math.max(0.0f, offset);
    }

    public static void setApplyRoll(boolean apply) {
        applyRoll = apply;
    }

    public static void setApplyPitch(boolean apply) {
        applyPitch = apply;
    }

    public static void setApplyYaw(boolean apply) {
        applyYaw = apply;
    }

    public static PlayerRagdollData getOrCreateRagdoll(LocalPlayer player) {
        return playerRagdolls.computeIfAbsent(player.getUUID(), uuid -> new PlayerRagdollData(player));
    }

    public static void removeRagdoll(UUID playerId) {
        PlayerRagdollData data = playerRagdolls.remove(playerId);
        if (data != null) {
            data.cleanup();
        }
    }

    @SubscribeEvent
    public static void onComputeCameraAngles(ViewportEvent.ComputeCameraAngles event) {
        if (!enabled) return;

        Minecraft mc = Minecraft.getInstance();
        if (mc.player == null) return;

        if (mc.options.getCameraType().isFirstPerson()) {
            LocalPlayer player = mc.player;
            PlayerRagdollData ragdoll = getOrCreateRagdoll(player);

            float partialTicks = (float) event.getPartialTick();
            ragdoll.update(partialTicks);

            applyRagdollCameraOffset(event, ragdoll, partialTicks);
        }
    }

    private static void applyRagdollCameraOffset(ViewportEvent.ComputeCameraAngles event, 
                                                  PlayerRagdollData ragdoll, 
                                                  float partialTicks) {
        Vec3 headOffset = ragdoll.getHeadOffset(partialTicks);
        Quaternionf headRotation = ragdoll.getHeadRotation(partialTicks);

        if (headOffset.lengthSqr() < 0.0001 && 
            Math.abs(headRotation.x) < 0.001 && 
            Math.abs(headRotation.y) < 0.001 && 
            Math.abs(headRotation.z) < 0.001) {
            return;
        }

        float yawOffset = 0, pitchOffset = 0, rollOffset = 0;

        if (applyYaw) {
            yawOffset = (float) Math.toDegrees(Math.atan2(headOffset.x, -headOffset.z));
        }
        if (applyPitch) {
            pitchOffset = (float) Math.toDegrees(Math.asin(Math.max(-1, Math.min(1, headOffset.y / Math.max(0.01, headOffset.length())))));
        }
        if (applyRoll) {
            rollOffset = (float) Math.toDegrees(Math.atan2(
                2.0 * (headRotation.w * headRotation.z + headRotation.x * headRotation.y),
                1.0 - 2.0 * (headRotation.y * headRotation.y + headRotation.z * headRotation.z)
            ));
        }

        float maxOffsetDeg = (float) Math.toDegrees(Math.asin(Math.min(1.0, maxCameraOffset / 1.62)));
        yawOffset = clamp(yawOffset, -maxOffsetDeg, maxOffsetDeg);
        pitchOffset = clamp(pitchOffset, -maxOffsetDeg, maxOffsetDeg);
        rollOffset = clamp(rollOffset, -maxOffsetDeg, maxOffsetDeg);

        float currentYaw = event.getYaw();
        float currentPitch = event.getPitch();
        float currentRoll = event.getRoll();

        float smoothedYaw = lerp(currentYaw, currentYaw + yawOffset, cameraSmoothing);
        float smoothedPitch = lerp(currentPitch, currentPitch + pitchOffset, cameraSmoothing);
        float smoothedRoll = lerp(currentRoll, currentRoll + rollOffset, cameraSmoothing);

        event.setYaw(smoothedYaw);
        event.setPitch(smoothedPitch);
        event.setRoll(smoothedRoll);
    }

    private static float lerp(float a, float b, float t) {
        return a + (b - a) * t;
    }

    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }

    public static class PlayerRagdollData {
        private final UUID playerId;
        private final Map<String, Long> boneBodies = new ConcurrentHashMap<>();

        private Vec3 lastHeadOffset = Vec3.ZERO;
        private Quaternionf lastHeadRotation = new Quaternionf(0, 0, 0, 1);
        private Vec3 targetHeadOffset = Vec3.ZERO;
        private Quaternionf targetHeadRotation = new Quaternionf(0, 0, 0, 1);

        public PlayerRagdollData(LocalPlayer player) {
            this.playerId = player.getUUID();
            initializeRagdoll(player);
        }

        private void initializeRagdoll(LocalPlayer player) {
            if (!PhysicsBridge.isAvailable()) return;

            long headBody = PhysicsBridge.createRigidBodyWithShape(
                (float) player.getX(), (float) (player.getY() + 1.6), (float) player.getZ(),
                1.0f, PhysicsBridge.SHAPE_SPHERE, new float[]{0.15f}
            );
            if (headBody > 0) {
                boneBodies.put("head", headBody);
                PhysicsBridge.setLinearFactor(headBody, 1, 1, 1);
                PhysicsBridge.setAngularFactor(headBody, 1, 1, 1);
                PhysicsBridge.setDamping(headBody, 0.1f, 0.5f);
            }

            long chestBody = PhysicsBridge.createRigidBodyWithShape(
                (float) player.getX(), (float) (player.getY() + 1.2), (float) player.getZ(),
                5.0f, PhysicsBridge.SHAPE_BOX, new float[]{0.3f, 0.4f, 0.2f}
            );
            if (chestBody > 0) {
                boneBodies.put("chest", chestBody);
                PhysicsBridge.setLinearFactor(chestBody, 1, 1, 1);
                PhysicsBridge.setAngularFactor(chestBody, 1, 1, 1);
                PhysicsBridge.setDamping(chestBody, 0.1f, 0.3f);
            }

            Long headBodyId = boneBodies.get("head");
            Long chestBodyId = boneBodies.get("chest");
            if (headBodyId != null && chestBodyId != null) {
                PhysicsBridge.createConeTwistJoint(
                    chestBodyId, headBodyId,
                    0, 0.2f, 0,
                    0, -0.15f, 0,
                    0.3f, 0.3f, 0.5f
                );
            }
        }

        public void update(float partialTicks) {
            if (!PhysicsBridge.isAvailable()) return;

            Minecraft mc = Minecraft.getInstance();
            LocalPlayer player = mc.player;
            if (player == null) return;

            Vec3 playerPos = player.position();

            Long chestBody = boneBodies.get("chest");
            if (chestBody != null) {
                float[] pos = PhysicsBridge.getPosition(chestBody);

                float targetX = (float) playerPos.x;
                float targetY = (float) (playerPos.y + 1.2);
                float targetZ = (float) playerPos.z;

                float springK = 50.0f;
                float damper = 5.0f;
                float dt = 0.05f;
                float vx = pos[0] - targetX;
                float vy = pos[1] - targetY;
                float vz = pos[2] - targetZ;

                PhysicsBridge.applyImpulse(chestBody, -vx * springK * dt, -vy * springK * dt, -vz * springK * dt);
                float[] vel = PhysicsBridge.getVelocity(chestBody);
                PhysicsBridge.applyImpulse(chestBody, -vel[0] * damper * dt, -vel[1] * damper * dt, -vel[2] * damper * dt);
            }

            Long headBody = boneBodies.get("head");
            if (headBody != null) {
                float[] headPos = PhysicsBridge.getPosition(headBody);
                float[] headRot = PhysicsBridge.getRotation(headBody);

                Vec3 eyePos = player.getEyePosition();
                targetHeadOffset = new Vec3(
                    headPos[0] - eyePos.x,
                    headPos[1] - eyePos.y,
                    headPos[2] - eyePos.z
                );

                targetHeadRotation = new Quaternionf(headRot[0], headRot[1], headRot[2], headRot[3]);

                lastHeadOffset = lastHeadOffset.lerp(targetHeadOffset, 0.2);
                lastHeadRotation.slerp(targetHeadRotation, 0.2f);
            }
        }

        public Vec3 getHeadOffset(float partialTicks) {
            return lastHeadOffset;
        }

        public Quaternionf getHeadRotation(float partialTicks) {
            return lastHeadRotation;
        }

        public void cleanup() {
            for (Long bodyId : boneBodies.values()) {
                PhysicsBridge.destroyRigidBody(bodyId);
            }
            boneBodies.clear();
        }
    }
}