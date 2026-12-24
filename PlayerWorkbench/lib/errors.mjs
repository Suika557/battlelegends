export class GameError extends Error {
    constructor(message, code = 'GAME_ERROR', extra = {}) {
        super(message);
        this.name = 'GameError';
        this.code = code;
        Object.assign(this, extra);
    }
}
