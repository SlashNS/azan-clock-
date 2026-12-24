import * as SecureStore from 'expo-secure-store';
// Keys for the clocks live in the phone's keychain
export const load = async (k: string) => { try { return await SecureStore.getItemAsync(k); } catch { return null; } };
export const save = async (k: string, v: string) => { await SecureStore.setItemAsync(k, v, { keychainAccessible: SecureStore.AFTER_FIRST_UNLOCK_THIS_DEVICE_ONLY }); };
