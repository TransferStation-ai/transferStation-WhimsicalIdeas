package transferstation.transferstation_whimsicalideas.mixin;

import net.minecraft.world.item.ItemStack;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Pseudo;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import transferstation.transferstation_whimsicalideas.item.ApplePhoneItem;

@Pseudo
@Mixin(targets = "com.github.tartaricacid.netmusic.inventory.MusicPlayerInv")
public abstract class MusicPlayerInvMixin {

    @Inject(method = "isItemValid", at = @At("HEAD"), cancellable = true)
    private void acceptApplePhone(int slot, ItemStack stack, CallbackInfoReturnable<Boolean> cir) {
        if (stack.getItem() instanceof ApplePhoneItem) {
            cir.setReturnValue(true);
        }
    }
}
