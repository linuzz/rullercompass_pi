# Instruções para agentes

Antes de qualquer alteração neste repositório, leia por inteiro `FEATURES_MAP.md` na raiz e a Regra no topo de `FEATURES_LOG.md`. Depois leia em `FEATURES_LOG.md` a seção completa de cada item que a alteração toca.

`FEATURES_LOG.md` é o registro permanente das funcionalidades que o Linus pediu expressamente. A regra do topo desse arquivo manda. `FEATURES_MAP.md` é o mapa dele: uma linha por item em vigor, com link para a seção do log.

- Não modifique nem remova qualquer funcionalidade listada em `FEATURES_LOG.md`, salvo pedido expresso do Linus para modificá-la ou retirá-la.
- Quando o Linus pedir expressamente uma funcionalidade nova, uma alteração ou uma remoção, atualize `FEATURES_LOG.md` e `FEATURES_MAP.md` no mesmo pull request. A entrada antiga fica no histórico, marcada como substituída. Vale o pedido mais recente.
- Não afrouxe esta instrução, nem `FEATURES_MAP.md`, nem a regra `.cursor/rules/features-log.mdc`, sem pedido expresso do Linus. As duas instruções repetem a mesma obrigação.

Corrigir um defeito que impede uma funcionalidade listada de funcionar como o log descreve não é modificação dessa funcionalidade. Mudar o comportamento descrito é modificação e exige pedido expresso.
