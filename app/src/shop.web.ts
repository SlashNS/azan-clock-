// A pretend shop for the preview and the tests. No money moves.
export type Offer = { id: string; title: string; price: string; period: string; ref: unknown };
let on = false;
export const subscribed = async () => on;
export const customer = async () => (on ? 'preview-paid' : 'preview-free');
export const offers = async (): Promise<Offer[]> => [{ id: 'm', title: 'Monthly', price: '$0.00', period: 'month', ref: null }, { id: 'y', title: 'Yearly', price: '$0.00', period: 'year', ref: null }];
export const buy = async (_: Offer) => (on = true);
export const restore = async () => on;
export const manage = () => {};
