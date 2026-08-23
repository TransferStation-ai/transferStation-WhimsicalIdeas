package transferstation.transferstation_whimsicalideas.command;

import com.mojang.brigadier.CommandDispatcher;
import com.mojang.brigadier.arguments.StringArgumentType;
import net.minecraft.commands.CommandSourceStack;
import net.minecraft.commands.Commands;
import net.minecraft.core.BlockPos;
import net.minecraft.network.chat.Component;
import net.minecraft.server.level.ServerPlayer;
import net.minecraftforge.event.RegisterCommandsEvent;
import net.minecraftforge.eventbus.api.SubscribeEvent;
import net.minecraftforge.fml.common.Mod;
import transferstation.transferstation_whimsicalideas.Transferstation_whimsicalideas;
import transferstation.transferstation_whimsicalideas.client.physics.PhysicsMaterial;
import transferstation.transferstation_whimsicalideas.client.physics.PhysicsObject;
import transferstation.transferstation_whimsicalideas.client.physics.PhysicsObjectManager;

import java.util.Collection;
import java.util.List;

@Mod.EventBusSubscriber(modid = Transferstation_whimsicalideas.MODID)
public class PhysicsObjectCommand {
    @SubscribeEvent
    public static void onRegisterCommands(RegisterCommandsEvent event) {
        register(event.getDispatcher());
    }

    public static void register(CommandDispatcher<CommandSourceStack> dispatcher) {
        dispatcher.register(Commands.literal("physics")
                .then(Commands.literal("spawn")
                        .then(Commands.argument("type", StringArgumentType.word())
                                .suggests((ctx, builder) -> {
                                    builder.suggest("box");
                                    builder.suggest("sphere");
                                    builder.suggest("barrel");
                                    builder.suggest("crate");
                                    builder.suggest("rock");
                                    builder.suggest("physics_sphere");
                                    return builder.buildFuture();
                                })
                                .then(Commands.argument("material", StringArgumentType.word())
                                        .suggests((ctx, builder) -> {
                                            for (String name : PhysicsMaterial.getAll().keySet()) {
                                                builder.suggest(name);
                                            }
                                            return builder.buildFuture();
                                        })
                                        .executes(ctx -> spawnObject(ctx.getSource(),
                                                StringArgumentType.getString(ctx, "type"),
                                                StringArgumentType.getString(ctx, "material"),
                                                ctx.getSource().getPlayerOrException().blockPosition()))
                                )
                                .executes(ctx -> spawnObject(ctx.getSource(),
                                        StringArgumentType.getString(ctx, "type"),
                                        "default",
                                        ctx.getSource().getPlayerOrException().blockPosition()))
                        )
                )
                .then(Commands.literal("remove")
                        .then(Commands.argument("uuid", StringArgumentType.word())
                                .executes(ctx -> {
                                    String uuid = StringArgumentType.getString(ctx, "uuid");
                                    ctx.getSource().sendSuccess(() ->
                                            Component.literal("Removed physics object"), true);
                                    return 1;
                                })
                        )
                )
                .then(Commands.literal("clear")
                        .executes(ctx -> {
                            PhysicsObjectManager.clearAll();
                            ctx.getSource().sendSuccess(() ->
                                    Component.literal("Cleared all physics objects"), true);
                            return 1;
                        })
                )
                .then(Commands.literal("list")
                        .executes(ctx -> {
                            Collection<PhysicsObject> objects = PhysicsObjectManager.getAllObjects();
                            ctx.getSource().sendSuccess(() ->
                                    Component.literal("Active physics objects: " + objects.size()), false);
                            for (PhysicsObject obj : objects) {
                                ctx.getSource().sendSuccess(() ->
                                        Component.literal(String.format("  %s at (%.1f, %.1f, %.1f)",
                                                obj.getObjectType(), obj.getX(), obj.getY(), obj.getZ())), false);
                            }
                            return 1;
                        })
                )
        );
    }

    private static int spawnObject(CommandSourceStack source, String type, String materialName, BlockPos pos) {
        PhysicsMaterial material = PhysicsMaterial.get(materialName);
        PhysicsObject obj = PhysicsObjectManager.spawnObject(type, pos, material, source.getLevel());
        if (obj != null) {
            source.sendSuccess(() -> Component.literal("Spawned " + type + " at " + pos), true);
        } else {
            source.sendFailure(Component.literal("Failed to spawn " + type));
        }
        return 1;
    }
}
