import {slots} from './model.mjs';

export const PROFILE_VERSION = 1;
export const EQUIPMENT_VERSION = 1;
export const PAGE_COLUMNS = 10;
export const PAGE_ROWS = 5;
export const PAGE_CELLS = PAGE_COLUMNS * PAGE_ROWS;
export const STARTER_GOLD = 100000;
export const MAX_TRANSACTIONS = 100;
export const TRANSACTIONS_PER_PAGE = 20;
export const PLAN_COUNT = 5;
export const PLAN_NAME_MAX = 12;
export const MAX_BODY_BYTES = 1048576;
export const SLOT_KEYS = Object.keys(slots);
export const SLOT_LABELS = slots;
export const SECOND_KEYS = ['interval', 'reload', 'ads', 'runToFireDelay', 'aiInterval', 'hipSpreadRecoveryDelay'];
export const ITEM_PRICE = 1;
