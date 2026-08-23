package transferstation.transferstation_whimsicalideas.physics;

import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraft.world.phys.HitResult;
import net.minecraftforge.event.entity.player.AttackEntityEvent;
import net.minecraftforge.event.entity.player.PlayerInteractEvent;
import net.minecraftforge.eventbus.api.SubscribeEvent;
import net.minecraftforge.fml.common.Mod;
import transferstation.transferstation_whimsicalideas.Transferstation_whimsicalideas;
import transferstation.transferstation_whimsicalideas.client.physics.PlayerPhysicsInteraction;
import transferstation.transferstation_whimsicalideas.client.physics.PhysicsObject;

/**
 * Server-side event handlers for physics object interaction.
 * This class handles right-click and attack events on physics objects.
 */
@Mod.EventBusSubscriber(modid = Transferstation_whimsicalideas.MODID, bus = Mod.EventBusSubscriber.Bus.FORGE)
public class PhysicsInteractionEvents {

    @SubscribeEvent
    public static void onPlayerInteract(PlayerInteractEvent.RightClickBlock event) {
        if (event.getEntity().level().isClientSide) return;

        Player player = event.getEntity();
        PhysicsObject obj = PlayerPhysicsInteraction.raycastToPhysicsObject(player, 5.0);
        if (obj != null) {
            PlayerPhysicsInteraction.handleRightClick(player, obj);
            event.setCanceled(true);
        }
    }

    @SubscribeEvent
    public static void onAttack(AttackEntityEvent event) {
        if (event.getEntity().level().isClientSide) return;

        if (event.getTarget() instanceof PhysicsObject obj) {
            PlayerPhysicsInteraction.handleLeftClick(event.getEntity(), obj);
            event.setCanceled(true);
        }
    }
}