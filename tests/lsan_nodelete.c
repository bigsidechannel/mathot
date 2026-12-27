/** @file lsan_nodelete.c
 * @brief Linux LSan GPU testlerinde dlclose ile dış modül adlarının
 * kaybolmasını önler.
 *
 * Yalnızca Linux üzerinde AddressSanitizer/LeakSanitizer ile derlenen GPU
 * test hedeflerine bağlanır; libmathot.a veya normal derlemelere girmez.
 * SDL3 ve Vulkan yükleyicisinin dlopen ile yüklediği sistem kitaplıkları
 * (libX11, Mesa, NVIDIA) süreç çıkışına kadar eşli kalır; böylece LSan
 * sahte erişilemezlik üretmez ve dar lsan.supp yalnız dış sürücüleri eşler.
 */

int dlclose(void *handle);

int dlclose(void *handle) {
  (void)handle;
  return 0;
}
