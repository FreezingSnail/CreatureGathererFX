# Healing before Trail

From the starting tile (78,76), walk three tiles west and two north to
(75,74). Face north and press A. The door at (75,73) takes you to (19,98).
Move two tiles left to (17,98), face north and press A to heal at (17,97).
Return to (19,98) and use the south mat at (19,99) to leave. The second
early healer is at (18,9) inside the Trail lobby.

The three ordinary doors at (75,73), (83,72) and (53,74) had explicit story
gates on their stand and face scripts. Their street approaches were walkable.
The Trail healer was already available. The town sign now explains where to
find the rest house. The Meadow clinic and west crossing retain their gates.

Only the three 8-by-4 rooms declared in `data/areas/interiors.toml` extend
fresh traversal. The area validator also requires a direct ungated link from
the first area into each declared room. A test with a one-cell exception
ensures a reachable neighbor outside the declared bounds still fails.

The VM tests exercise the three starters before and after marking Wren defeated, at zero and partial HP at both
healers and both forms of door entry before and after Trail. The packed
journey checks confirm the four-page town sign closes before testing the
west crossing. Test the Wren fight manually by returning to the rest house
from (61,73) and checking each party member before continuing to Trail.
