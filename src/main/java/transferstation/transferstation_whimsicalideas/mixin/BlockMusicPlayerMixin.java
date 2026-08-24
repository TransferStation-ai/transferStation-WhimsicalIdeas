package transferstation.transferstation_whimsicalideas.mixin;

import com.github.tartaricacid.netmusic.tileentity.TileEntityMusicPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.InteractionResult;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.Item;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.level.Level;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraftforge.items.ItemStackHandler;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Pseudo;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import transferstation.transferstation_whimsicalideas.item.ApplePhoneItem;
//某些小学生：冰冰冰冰 Bang，bang，bang哦哦，那那那
@Pseudo
@Mixin(targets = "com.github.tartaricacid.netmusic.block.BlockMusicPlayer")
public abstract class BlockMusicPlayerMixin {

    @Inject(method = "m_6227_", at = @At("HEAD"), cancellable = true)
    private void handleApplePhone(BlockState state, Level level, BlockPos pos, Player player,
                                  InteractionHand hand, BlockHitResult hit,
                                  CallbackInfoReturnable<InteractionResult> cir) {
        if (hand == InteractionHand.OFF_HAND) {
            return;
        }
        if (!(level.getBlockEntity(pos) instanceof TileEntityMusicPlayer musicPlayer)) {
            return;
        }
        ItemStackHandler handler = musicPlayer.getPlayerInv();
        ItemStack slot0 = handler.getStackInSlot(0);
        ItemStack inHand = player.getMainHandItem();

        // 取出手机
        if (!slot0.isEmpty() && slot0.getItem() instanceof ApplePhoneItem) {
            if (!level.isClientSide) {
                ItemStack extract = handler.extractItem(0, 1, false);
                Block.popResource(level, pos, extract);
                level.levelEvent(null, 1011, pos, 0);
            }
            cir.setReturnValue(InteractionResult.sidedSuccess(level.isClientSide));
            return;
        }

        // 插入手机
        if (slot0.isEmpty() && inHand.getItem() instanceof ApplePhoneItem) {
            int discId = Item.getId(inHand.getItem());
            if (!level.isClientSide) {
                handler.insertItem(0, inHand.copy(), false);
                if (!player.isCreative()) {
                    inHand.shrink(1);
                }
                musicPlayer.markDirty();
                level.levelEvent(null, 1010, pos, discId);
            }
            cir.setReturnValue(InteractionResult.sidedSuccess(level.isClientSide));
        }
    }
}
