package transferstation.transferstation_whimsicalideas.command;

import com.mojang.brigadier.CommandDispatcher;
import com.mojang.brigadier.arguments.IntegerArgumentType;
import com.mojang.brigadier.context.CommandContext;
import net.minecraft.commands.CommandSourceStack;
import net.minecraft.commands.Commands;
import net.minecraft.network.chat.Component;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.EntityType;
import net.minecraftforge.event.RegisterCommandsEvent;
import net.minecraftforge.eventbus.api.SubscribeEvent;
import net.minecraftforge.fml.common.Mod;
import net.minecraftforge.registries.RegistryObject;
import transferstation.transferstation_whimsicalideas.ModelSyncManager;
import transferstation.transferstation_whimsicalideas.Transferstation_whimsicalideas;
import transferstation.transferstation_whimsicalideas.client.model.NpcEntity;
import transferstation.transferstation_whimsicalideas.client.model.NpcModelRegistry;
import transferstation.transferstation_whimsicalideas.client.model.YsmModelReader;

import java.util.List;
import java.util.Random;

@Mod.EventBusSubscriber(modid = Transferstation_whimsicalideas.MODID)
public class BotSummonCommand {

    private static final Random RANDOM = new Random();

    @SubscribeEvent
    public static void onRegisterCommands(RegisterCommandsEvent event) {
        CommandDispatcher<CommandSourceStack> dispatcher = event.getDispatcher();

        dispatcher.register(Commands.literal("bot")
            .requires(source -> source.hasPermission(2))
            .then(Commands.literal("summon")
                .then(Commands.argument("count", IntegerArgumentType.integer(1, 100))
                    .executes(BotSummonCommand::summonBots)))
            .then(Commands.literal("list")
                .executes(BotSummonCommand::listModels))
        );
    }

    private static int summonBots(CommandContext<CommandSourceStack> ctx) {
        CommandSourceStack source = ctx.getSource();
        int count = IntegerArgumentType.getInteger(ctx, "count");

        ServerLevel level = source.getLevel();
        if (level.isClientSide()) return 0;

        List<String> npcModels = NpcModelRegistry.getAvailableNpcModels();
        List<String> ysmNames = YsmModelReader.getYsmModelNames();

        if (npcModels.isEmpty() && ysmNames.isEmpty()) {
            source.sendFailure(Component.literal("§cNo models available."));
            return 0;
        }

        ServerPlayer summoner;
        try {
            summoner = source.getPlayerOrException();
        } catch (Exception e) {
            source.sendFailure(Component.literal("§cMust be run by a player."));
            return 0;
        }

        int summoned = 0;

        for (int i = 0; i < count; i++) {
            boolean useYsm = !ysmNames.isEmpty() && (npcModels.isEmpty() || RANDOM.nextBoolean());

            String modelName;
            String displayName;

            if (useYsm) {
                int idx = RANDOM.nextInt(ysmNames.size());
                displayName = ysmNames.get(idx);
                String ysmPath = YsmModelReader.getRandomYsmModelPath();
                modelName = "ysm:" + (ysmPath != null ? ysmPath : displayName);
            } else {
                modelName = npcModels.get(RANDOM.nextInt(npcModels.size()));
                displayName = modelName.contains("/")
                    ? modelName.substring(modelName.lastIndexOf('/') + 1) : modelName;
            }

            String entityId = useYsm
                ? "ysm_" + modelName.replace('/', '_').replace('\\', '_').replace(':', '_')
                : NpcModelRegistry.getEntityIdForModel(modelName);
            RegistryObject<EntityType<?>> registeredType = entityId != null
                ? NpcModelRegistry.getRegisteredNpc(entityId) : null;

            if (registeredType == null || !registeredType.isPresent()) {
                if (!npcModels.isEmpty()) {
                    String fallbackModel = npcModels.get(RANDOM.nextInt(npcModels.size()));
                    String fallbackId = NpcModelRegistry.getEntityIdForModel(fallbackModel);
                    registeredType = fallbackId != null ? NpcModelRegistry.getRegisteredNpc(fallbackId) : null;
                    if (registeredType == null || !registeredType.isPresent()) continue;
                    modelName = fallbackModel;
                    displayName = fallbackModel.contains("/")
                        ? fallbackModel.substring(fallbackModel.lastIndexOf('/') + 1) : fallbackModel;
                    useYsm = false;
                } else {
                    continue;
                }
            }

            NpcEntity npc = new NpcEntity(registeredType.get(), level, modelName);
            double offsetX = (RANDOM.nextDouble() - 0.5) * 4.0;
            double offsetZ = (RANDOM.nextDouble() - 0.5) * 4.0;
            npc.moveTo(
                source.getPosition().x + offsetX,
                source.getPosition().y,
                source.getPosition().z + offsetZ,
                RANDOM.nextFloat() * 360f,
                0f
            );
            npc.getNpcData().setOwnerUUID(summoner.getUUID());
            level.addFreshEntity(npc);

            summoned++;
        }

        ModelSyncManager.scanAndSync();

        int finalSummoned = summoned;
        source.sendSuccess(() -> Component.literal("§aSummoned " + finalSummoned + " bot(s)"), true);
        return summoned;
    }

    private static int listModels(CommandContext<CommandSourceStack> ctx) {
        CommandSourceStack source = ctx.getSource();

        YsmModelReader.initialize();

        List<String> npcModels = NpcModelRegistry.getAvailableNpcModels();
        List<String> ysmModels = YsmModelReader.getYsmModelNames();

        source.sendSuccess(() -> Component.literal("§6=== NPC Models (" + npcModels.size() + ") ==="), false);
        for (String model : npcModels) {
            source.sendSuccess(() -> Component.literal("§7 - " + model), false);
        }

        if (!ysmModels.isEmpty()) {
            source.sendSuccess(() -> Component.literal("§6=== YSM Models (" + ysmModels.size() + ") ==="), false);
            for (String model : ysmModels) {
                source.sendSuccess(() -> Component.literal("§7 - " + model), false);
            }
        }

        source.sendSuccess(() -> Component.literal("§eTotal spawnable: " + (npcModels.size() + ysmModels.size())), false);
        return 1;
    }
}
