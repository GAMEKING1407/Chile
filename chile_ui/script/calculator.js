function formatNumber(value) {
    if (!Number.isFinite(value)) return null;
    if (Object.is(value, -0)) return "0";
    if (Math.abs(value - Math.round(value)) < 1e-9 && Math.abs(value) < 1e15) {
        return String(Math.round(value));
    }
    return String(parseFloat(value.toFixed(6)));
}

function evaluateUnitConversion(query) {
    const match = query.match(/^(-?(?:\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?)\s*([a-zA-Z°]+)\s+(?:to|in)\s+([a-zA-Z°]+)$/i);
    if (!match) return null;

    const value = Number(match[1]);
    const from = match[2].toLowerCase().replace("°", "");
    const to = match[3].toLowerCase().replace("°", "");
    const aliases = {
        c: "C", celsius: "C", f: "F", fahrenheit: "F", k: "K", kelvin: "K",
        m: "m", meter: "m", meters: "m", km: "km", kilometer: "km", kilometers: "km",
        cm: "cm", centimeter: "cm", centimeters: "cm", mm: "mm", millimeter: "mm", millimeters: "mm",
        mi: "mi", mile: "mi", miles: "mi", ft: "ft", foot: "ft", feet: "ft",
        in: "in", inch: "in", inches: "in", yd: "yd", yard: "yd", yards: "yd",
        kg: "kg", kilogram: "kg", kilograms: "kg", g: "g", gram: "g", grams: "g",
        lb: "lb", lbs: "lb", pound: "lb", pounds: "lb", oz: "oz", ounce: "oz", ounces: "oz",
        b: "B", byte: "B", bytes: "B", kb: "KB", mb: "MB", gb: "GB", tb: "TB"
    };

    const fromUnit = aliases[from];
    const toUnit = aliases[to];
    if (!fromUnit || !toUnit || fromUnit === toUnit || !Number.isFinite(value)) return null;

    if (["C", "F", "K"].includes(fromUnit) && ["C", "F", "K"].includes(toUnit)) {
        const celsius = fromUnit === "C" ? value : fromUnit === "F" ? ((value - 32) * 5) / 9 : value - 273.15;
        const result = toUnit === "C" ? celsius : toUnit === "F" ? (celsius * 9) / 5 + 32 : celsius + 273.15;
        return {
            label: "Temperature Conversion",
            input: `${formatNumber(value)} °${fromUnit}`,
            answer: `${formatNumber(result)} °${toUnit}`
        };
    }

    const units = {
        m: [0, 1], km: [0, 1000], cm: [0, 0.01], mm: [0, 0.001],
        mi: [0, 1609.344], ft: [0, 0.3048], in: [0, 0.0254], yd: [0, 0.9144],
        kg: [1, 1], g: [1, 0.001], lb: [1, 0.45359237], oz: [1, 0.028349523],
        B: [2, 1], KB: [2, 1024], MB: [2, 1048576], GB: [2, 1073741824], TB: [2, 1099511627776]
    };
    const fromInfo = units[fromUnit];
    const toInfo = units[toUnit];
    if (!fromInfo || !toInfo || fromInfo[0] !== toInfo[0]) return null;

    return {
        label: "Unit Conversion",
        input: `${formatNumber(value)} ${fromUnit}`,
        answer: `${formatNumber((value * fromInfo[1]) / toInfo[1])} ${toUnit}`
    };
}

function tokenize(expression) {
    const tokens = [];
    let remaining = expression;

    while (remaining.length) {
        const whitespace = remaining.match(/^\s+/);
        if (whitespace) {
            remaining = remaining.slice(whitespace[0].length);
            continue;
        }

        const number = remaining.match(/^(?:\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?/i);
        if (number) {
            tokens.push({ type: "number", value: Number(number[0]) });
            remaining = remaining.slice(number[0].length);
            continue;
        }

        const identifier = remaining.match(/^[a-z]+/i);
        if (identifier) {
            tokens.push({ type: "identifier", value: identifier[0].toLowerCase() });
            remaining = remaining.slice(identifier[0].length);
            continue;
        }

        const operator = remaining.match(/^\*\*|^[()+\-*\/%^,]/);
        if (!operator) throw new Error("Invalid calculator input");
        tokens.push({ type: "operator", value: operator[0] });
        remaining = remaining.slice(operator[0].length);
    }

    return tokens;
}

function evaluateExpression(expression) {
    const tokens = tokenize(expression);
    let position = 0;
    const useDegrees =
        typeof localStorage !== "undefined" &&
        localStorage.getItem("chile-calculator-angle-mode") === "degrees";
    const toRadians = (value) => useDegrees ? (value * Math.PI) / 180 : value;
    const fromRadians = (value) => useDegrees ? (value * 180) / Math.PI : value;
    const constants = { pi: Math.PI, e: Math.E, tau: Math.PI * 2 };
    const functions = {
        abs: Math.abs, sqrt: Math.sqrt, cbrt: Math.cbrt,
        sin: (value) => Math.sin(toRadians(value)),
        cos: (value) => Math.cos(toRadians(value)),
        tan: (value) => Math.tan(toRadians(value)),
        asin: (value) => fromRadians(Math.asin(value)),
        acos: (value) => fromRadians(Math.acos(value)),
        atan: (value) => fromRadians(Math.atan(value)),
        sinh: Math.sinh, cosh: Math.cosh, tanh: Math.tanh,
        ln: Math.log, log: Math.log10, log10: Math.log10, log2: Math.log2,
        exp: Math.exp, floor: Math.floor, ceil: Math.ceil,
        round: Math.round, trunc: Math.trunc, sign: Math.sign,
        min: Math.min, max: Math.max, pow: Math.pow, hypot: Math.hypot
    };

    function peek(value) {
        return tokens[position] && tokens[position].value === value;
    }

    function parsePrimary() {
        const token = tokens[position++];
        if (!token) throw new Error("Expected a value");

        if (token.type === "number") return token.value;
        if (token.value === "(") {
            const value = parseAdditive();
            if (!peek(")")) throw new Error("Missing closing parenthesis");
            position++;
            return value;
        }
        if (token.type !== "identifier") throw new Error("Expected a value");

        if (peek("(")) {
            const fn = functions[token.value];
            if (!fn) throw new Error("Unknown function");
            position++;
            const args = [];
            if (!peek(")")) {
                do {
                    args.push(parseAdditive());
                    if (!peek(",")) break;
                    position++;
                } while (true);
            }
            if (!peek(")")) throw new Error("Missing closing parenthesis");
            position++;
            if (!args.length || ((token.value === "min" || token.value === "max" || token.value === "hypot") && args.length < 2)) {
                throw new Error("Invalid function arguments");
            }
            return fn(...args);
        }

        if (!(token.value in constants)) throw new Error("Unknown constant");
        return constants[token.value];
    }

    function parsePower() {
        const base = parsePrimary();
        if (peek("^") || peek("**")) {
            position++;
            return base ** parseUnary();
        }
        return base;
    }

    function parseUnary() {
        if (peek("+")) {
            position++;
            return parseUnary();
        }
        if (peek("-")) {
            position++;
            return -parseUnary();
        }
        return parsePower();
    }

    function startsImplicitFactor() {
        const token = tokens[position];
        return token && (token.type === "number" || token.type === "identifier" || token.value === "(");
    }

    function parseMultiplicative() {
        let value = parseUnary();
        while (peek("*") || peek("/") || peek("%") || startsImplicitFactor()) {
            const operator = tokens[position].value;
            if (operator === "*" || operator === "/" || operator === "%") position++;
            const right = parseUnary();
            if (operator === "/") value /= right;
            else if (operator === "%") value %= right;
            else value *= right;
        }
        return value;
    }

    function parseAdditive() {
        let value = parseMultiplicative();
        while (peek("+") || peek("-")) {
            const operator = tokens[position++].value;
            const right = parseMultiplicative();
            value = operator === "+" ? value + right : value - right;
        }
        return value;
    }

    const result = parseAdditive();
    if (position !== tokens.length || !Number.isFinite(result)) throw new Error("Invalid result");
    return result;
}

export function evaluateInstantAnswer(rawQuery) {
    const query = rawQuery.trim().replace(/=+$/, "").trim();
    if (!query) return null;

    const conversion = evaluateUnitConversion(query);
    if (conversion) return conversion;

    try {
        const result = evaluateExpression(query);
        if (!/[+\-*\/%^()]|\*\*|\b(?:sqrt|cbrt|sin|cos|tan|asin|acos|atan|sinh|cosh|tanh|ln|log|log10|log2|exp|floor|ceil|round|trunc|sign|min|max|pow|hypot|pi|tau|e)\b/i.test(query)) {
            return null;
        }

        const answer = formatNumber(result);
        if (answer === null) return null;
        return {
            label: "Calculator",
            input: `${query} =`,
            answer
        };
    } catch {
        return null;
    }
}
